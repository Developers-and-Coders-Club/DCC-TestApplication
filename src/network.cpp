#include "network.h"
#include "debug.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
    #include <winsock2.h>
    #include <windows.h>
    #include <ws2ipdef.h>
    #include <iphlpapi.h>
    #include <netioapi.h>
    #pragma comment(lib, "iphlpapi.lib")
#elif defined(__APPLE__)
    #include <Network/Network.h>
    #include <dispatch/dispatch.h>
#else
    // Linux
    #include <sys/socket.h>
    #include <net/if.h>
    #include <linux/rtnetlink.h>
    #include <unistd.h>
    #include <cstring>
    #include <dirent.h>
#endif

namespace dcc {

#if defined(__APPLE__)
struct MacPathState {
    std::atomic<bool> online{false};
    std::atomic<bool> initialized{false};
    std::atomic<bool> cancelled{false};
    std::mutex init_mutex;
    std::condition_variable init_cv;
};

static bool path_is_online(nw_path_t path) {
    if (!path) {
        return false;
    }
    if (__builtin_available(macOS 10.14, *)) {
        if (nw_path_get_status(path) != nw_path_status_satisfied) {
            return false;
        }
        return nw_path_uses_interface_type(path, nw_interface_type_wifi) ||
               nw_path_uses_interface_type(path, nw_interface_type_wired) ||
               nw_path_uses_interface_type(path, nw_interface_type_cellular);
    }
    return false;
}
#endif

struct MonitorCore {
    std::atomic<bool> last_state{false};
    std::atomic<bool> polling_active{false};
    std::mutex serial_mutex;
    std::condition_variable serial_cv;

#if defined(__APPLE__)
    std::shared_ptr<MacPathState> mac_state;
    nw_path_monitor_t mac_monitor = nullptr;
    dispatch_queue_t mac_queue = nullptr;

    MonitorCore() {
        mac_state = std::make_shared<MacPathState>();
        if (__builtin_available(macOS 10.14, *)) {
            mac_queue = dispatch_queue_create("com.dcc.network_monitor", DISPATCH_QUEUE_SERIAL);
            mac_monitor = nw_path_monitor_create();
            if (mac_monitor && mac_queue) {
                std::shared_ptr<MacPathState> state = mac_state;
                nw_path_monitor_set_update_handler(mac_monitor, ^(nw_path_t path) {
                    if (state->cancelled.load(std::memory_order_acquire)) {
                        return;
                    }
                    const bool online = path_is_online(path);
                    state->online.store(online, std::memory_order_release);
                    if (!state->initialized.load(std::memory_order_acquire)) {
                        {
                            std::lock_guard<std::mutex> lock(state->init_mutex);
                            state->initialized.store(true, std::memory_order_release);
                        }
                        state->init_cv.notify_all();
                    }
                });
                nw_path_monitor_set_queue(mac_monitor, mac_queue);
                nw_path_monitor_start(mac_monitor);
            } else {
                DCC_WARN(Network, "Failed to initialize Network.framework path monitor");
                if (mac_monitor) {
                    nw_release(mac_monitor);
                    mac_monitor = nullptr;
                }
                if (mac_queue) {
                    dispatch_release(mac_queue);
                    mac_queue = nullptr;
                }
                mac_state->initialized.store(true, std::memory_order_release);
            }
        } else {
            DCC_WARN(Network, "Network.framework path monitor requires macOS 10.14+");
            mac_state->initialized.store(true, std::memory_order_release);
        }
    }

    ~MonitorCore() {
        if (mac_state) {
            {
                std::lock_guard<std::mutex> lock(mac_state->init_mutex);
                mac_state->cancelled.store(true, std::memory_order_release);
            }
            mac_state->init_cv.notify_all();
        }
        if (mac_monitor) {
            if (__builtin_available(macOS 10.14, *)) {
                nw_path_monitor_cancel(mac_monitor);
            }
            nw_release(mac_monitor);
            mac_monitor = nullptr;
        }
        if (mac_queue) {
            dispatch_release(mac_queue);
            mac_queue = nullptr;
        }
    }
#endif

    bool check_os_network() const;
};

struct PollSession {
    std::atomic<bool> running{true};
    std::mutex ready_mutex;
    std::condition_variable ready_cv;
    bool worker_ready = false;
    std::mutex wait_mutex;
    std::condition_variable wait_cv;
    std::mutex join_mutex;
    std::thread worker;
    std::thread::id worker_id{};
    std::atomic<bool> worker_retired{false};
    bool worker_exited = false; // Guarded by MonitorCore::serial_mutex
    std::vector<std::shared_ptr<PollSession>> wait_for_exit;
    NetworkMonitor::Callback callback;
    int interval_ms = 2000;
};

static bool is_current_worker(
    const std::shared_ptr<PollSession>& session,
    std::thread::id self_id
) {
    std::lock_guard<std::mutex> ready_lock(session->ready_mutex);
    return session->worker_ready && (session->worker_id == self_id);
}

static void signal_session_stop(
    const std::shared_ptr<MonitorCore>& core,
    const std::shared_ptr<PollSession>& session
) {
    {
        std::lock_guard<std::mutex> wait_lock(session->wait_mutex);
        session->running.store(false, std::memory_order_release);
    }
    session->wait_cv.notify_all();
    {
        std::lock_guard<std::mutex> serial_lock(core->serial_mutex);
    }
    core->serial_cv.notify_all();
}

static void retire_sessions(
    const std::vector<std::shared_ptr<PollSession>>& sessions,
    std::thread::id self_id,
    bool detach_self
) {
    for (const auto& session : sessions) {
        const bool is_self = is_current_worker(session, self_id);
        if (is_self && !detach_self) {
            continue;
        }
        std::lock_guard<std::mutex> join_lock(session->join_mutex);
        if (session->worker_retired.load(std::memory_order_acquire)) {
            continue;
        }
        if (is_self) {
            // Self-destruction inside worker callback: cannot join current thread.
            // Core and PollSession stay alive via shared_ptr until run_poll_loop returns.
            if (session->worker.joinable()) {
                session->worker.detach();
            }
            session->worker_retired.store(true, std::memory_order_release);
        } else {
            if (session->worker.joinable()) {
                session->worker.join();
            }
            session->callback = nullptr;
            session->worker_retired.store(true, std::memory_order_release);
        }
    }
}

static void prune_retired_sessions(std::vector<std::shared_ptr<PollSession>>& pending_joins) {
    pending_joins.erase(
        std::remove_if(pending_joins.begin(), pending_joins.end(),
            [](const std::shared_ptr<PollSession>& s) {
                return s->worker_retired.load(std::memory_order_acquire);
            }),
        pending_joins.end());
}

static void run_poll_loop(
    const std::shared_ptr<MonitorCore>& core,
    const std::shared_ptr<PollSession>& session
) {
    struct ExitNotifier {
        std::shared_ptr<MonitorCore> core;
        std::shared_ptr<PollSession> session;
        ~ExitNotifier() {
            {
                std::lock_guard<std::mutex> serial_lock(core->serial_mutex);
                session->worker_exited = true;
            }
            core->serial_cv.notify_all();
        }
    };
    ExitNotifier exit_notifier{core, session};

    {
        std::lock_guard<std::mutex> ready_lock(session->ready_mutex);
        session->worker_id = std::this_thread::get_id();
        session->worker_ready = true;
    }
    session->ready_cv.notify_all();

    if (!session->wait_for_exit.empty()) {
        std::unique_lock<std::mutex> serial_lock(core->serial_mutex);
        core->serial_cv.wait(serial_lock, [&]() {
            if (!session->running.load(std::memory_order_acquire)) {
                return true;
            }
            for (const auto& prev : session->wait_for_exit) {
                if (!prev->worker_exited) {
                    return false;
                }
            }
            return true;
        });
        session->wait_for_exit.clear();
    }

    DCC_DEBUG(Network, "Poll loop started, interval=%dms", session->interval_ms);
    while (session->running.load(std::memory_order_acquire)) {
        bool online = core->check_os_network();
        bool prev_online = core->last_state.exchange(online);
        if (session->callback) {
#if DCC_ENABLE_DEBUG_LOG
            bool changed = (prev_online != online);
            DCC_TRACE(Network, "Network state: %s",
                     changed ? (online ? "offline->online" : "online->offline") : "no change");
#else
            (void)prev_online;
#endif
            try {
                session->callback(online);
            } catch (const std::exception& e) {
                DCC_ERROR(Network, "NetworkMonitor callback threw exception: %s", e.what());
            } catch (...) {
                DCC_ERROR(Network, "NetworkMonitor callback threw unknown exception");
            }
        }
        if (!session->running.load(std::memory_order_acquire)) {
            break;
        }
        std::unique_lock<std::mutex> lock(session->wait_mutex);
        session->wait_cv.wait_for(
            lock,
            std::chrono::milliseconds(session->interval_ms),
            [&session]() {
                return !session->running.load(std::memory_order_acquire);
            });
    }
    DCC_DEBUG(Network, "Poll loop stopped");
}

struct NetworkMonitor::Impl {
    std::shared_ptr<MonitorCore> core;
    std::mutex lifecycle_mutex;
    std::shared_ptr<PollSession> active_session;
    std::vector<std::shared_ptr<PollSession>> pending_joins;

    Impl() : core(std::make_shared<MonitorCore>()) {}

    ~Impl() {
        std::vector<std::shared_ptr<PollSession>> remaining;
        {
            std::lock_guard<std::mutex> lifecycle_lock(lifecycle_mutex);
            if (active_session) {
                signal_session_stop(core, active_session);
                pending_joins.push_back(std::move(active_session));
                active_session.reset();
            }
            core->polling_active.store(false, std::memory_order_release);
            remaining.swap(pending_joins);
        }

        retire_sessions(remaining, std::this_thread::get_id(), /*detach_self=*/true);
    }
};

NetworkMonitor::NetworkMonitor() : pimpl_(std::make_unique<Impl>()) {
    DCC_DEBUG(Network, "NetworkMonitor constructed");
}
NetworkMonitor::~NetworkMonitor() {
    DCC_DEBUG(Network, "NetworkMonitor destroyed");
    stop();
}

// --- Platform-specific implementations ---

#if defined(_WIN32)

// Windows: Use GetAdaptersAddresses to check for active interfaces
bool MonitorCore::check_os_network() const {
    ULONG flags = GAA_FLAG_INCLUDE_PREFIX;
    ULONG family = AF_UNSPEC;
    ULONG size = 0;

    // First call to get required buffer size
    GetAdaptersAddresses(family, flags, nullptr, nullptr, &size);
    if (size == 0) return false;

    std::vector<BYTE> buffer(size);
    PIP_ADAPTER_ADDRESSES adapters = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buffer.data());

    DWORD result = GetAdaptersAddresses(family, flags, nullptr, adapters, &size);
    if (result != ERROR_SUCCESS) return false;

    for (PIP_ADAPTER_ADDRESSES adapter = adapters; adapter != nullptr; adapter = adapter->Next) {
        // Skip loopback, tunnel, and disabled interfaces
        if (adapter->OperStatus != IfOperStatusUp) continue;
        if (adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        if (adapter->IfType == IF_TYPE_TUNNEL) continue;

        //retrieve information about a network adapter and check whether it is a physically connected network interface
        MIB_IF_ROW2 interface_row{};
        interface_row.InterfaceLuid = adapter->Luid;
        if (GetIfEntry2(&interface_row) != NO_ERROR ||
            !interface_row.InterfaceAndOperStatusFlags.HardwareInterface ||
            interface_row.MediaConnectState != MediaConnectStateConnected) {
            continue;
        }

        // Check if it has a valid IP address (IPv4 or IPv6)
        for (PIP_ADAPTER_UNICAST_ADDRESS addr = adapter->FirstUnicastAddress; addr != nullptr; addr = addr->Next) {
            if (addr->Address.lpSockaddr->sa_family == AF_INET ||
                addr->Address.lpSockaddr->sa_family == AF_INET6) {
                return true; // Found active interface with IP
            }
        }
    }
    return false;
}

#elif defined(__APPLE__)

// macOS: Use Network.framework (nw_path_monitor_t)
bool MonitorCore::check_os_network() const {
    if (!mac_state) {
        return false;
    }
    if (!mac_state->initialized.load(std::memory_order_acquire) &&
        !mac_state->cancelled.load(std::memory_order_acquire)) {
        std::unique_lock<std::mutex> lock(mac_state->init_mutex);
        mac_state->init_cv.wait_for(lock, std::chrono::milliseconds(100), [this]() {
            return mac_state->initialized.load(std::memory_order_acquire) ||
                   mac_state->cancelled.load(std::memory_order_acquire);
        });
    }
    return mac_state->online.load(std::memory_order_acquire);
}
}

#else

// Linux: Check /sys/class/net for interfaces with carrier/operstate "up"
bool MonitorCore::check_os_network() const {
    DCC_TRACE(Network, "Checking network status (Linux)");
    const char* net_path = "/sys/class/net";
    DIR* dir = opendir(net_path);
    if (!dir) {
        DCC_WARN(Network, "Failed to open /sys/class/net");
        return false;
    }

    struct dirent* entry;
    bool found_active = false;

    while ((entry = readdir(dir)) != nullptr) {
        const char* iface = entry->d_name;

        // Skip loopback and virtual interfaces
        if (strcmp(iface, "lo") == 0) continue;
        if (strncmp(iface, "docker", 6) == 0) continue;
        if (strncmp(iface, "veth", 4) == 0) continue;
        if (strncmp(iface, "br-", 3) == 0) continue;
        if (strncmp(iface, "virbr", 5) == 0) continue;
        if (strncmp(iface, "tun", 3) == 0) continue;
        if (strncmp(iface, "tap", 3) == 0) continue;

        // Check operstate
        std::string operstate_path = std::string(net_path) + "/" + iface + "/operstate";
        std::ifstream operstate_file(operstate_path);
        if (operstate_file) {
            std::string state;
            std::getline(operstate_file, state);
            if (state == "up") {
                // Also check carrier for physical interfaces
                std::string carrier_path = std::string(net_path) + "/" + iface + "/carrier";
                std::ifstream carrier_file(carrier_path);
                if (carrier_file) {
                    std::string carrier;
                    std::getline(carrier_file, carrier);
                    if (carrier == "1") {
                        DCC_DEBUG(Network, "Active interface found: %s (carrier=1)", iface);
                        found_active = true;
                        break;
                    }
                } else {
                    // No carrier file (e.g., wireless), operstate "up" is enough
                    DCC_DEBUG(Network, "Active interface found: %s (no carrier file, wireless?)", iface);
                    found_active = true;
                    break;
                }
            }
        }
    }

    closedir(dir);
    DCC_TRACE(Network, "Network check result: %s", found_active ? "online" : "offline");
    return found_active;
}

#endif

void NetworkMonitor::start(int interval_ms, Callback cb) {
    if (interval_ms <= 0) {
        DCC_WARN(Network, "Invalid poll interval %dms; clamping to 100ms", interval_ms);
        interval_ms = 100;
    }

    const auto self_id = std::this_thread::get_id();
    std::unique_lock<std::mutex> lifecycle_lock(pimpl_->lifecycle_mutex);
    std::vector<std::shared_ptr<PollSession>> self_predecessors;
    while (true) {
        if (pimpl_->active_session &&
            pimpl_->active_session->running.load(std::memory_order_acquire)) {
            DCC_WARN(Network, "NetworkMonitor already running, ignoring start()");
            return;
        }
        prune_retired_sessions(pimpl_->pending_joins);
        std::vector<std::shared_ptr<PollSession>> to_join;
        self_predecessors.clear();
        for (const auto& pending : pimpl_->pending_joins) {
            if (pending->worker_retired.load(std::memory_order_acquire)) {
                continue;
            }
            if (is_current_worker(pending, self_id)) {
                self_predecessors.push_back(pending);
            } else {
                to_join.push_back(pending);
            }
        }
        if (to_join.empty()) {
            break;
        }
        lifecycle_lock.unlock();
        retire_sessions(to_join, self_id, /*detach_self=*/false);
        lifecycle_lock.lock();
    }

    DCC_INFO(Network, "Starting network monitor (interval=%dms)", interval_ms);
    auto session = std::make_shared<PollSession>();
    session->interval_ms = interval_ms;
    session->callback = std::move(cb);
    session->wait_for_exit = std::move(self_predecessors);
    if (session->wait_for_exit.empty()) {
        pimpl_->core->last_state.store(
            pimpl_->core->check_os_network(), std::memory_order_release);
    }
    session->worker = std::thread(run_poll_loop, pimpl_->core, session);
    {
        std::unique_lock<std::mutex> ready_lock(session->ready_mutex);
        session->ready_cv.wait(ready_lock, [&session]() {
            return session->worker_ready;
        });
    }
    pimpl_->core->polling_active.store(true, std::memory_order_release);
    pimpl_->active_session = session;
}

void NetworkMonitor::stop() {
    std::vector<std::shared_ptr<PollSession>> to_join;
    {
        std::lock_guard<std::mutex> lifecycle_lock(pimpl_->lifecycle_mutex);
        if (pimpl_->active_session) {
            DCC_INFO(Network, "Stopping network monitor");
            signal_session_stop(pimpl_->core, pimpl_->active_session);
            pimpl_->pending_joins.push_back(std::move(pimpl_->active_session));
            pimpl_->active_session.reset();
        } else {
            DCC_DEBUG(Network, "NetworkMonitor not running, ignoring stop()");
        }
        pimpl_->core->polling_active.store(false, std::memory_order_release);
        to_join = pimpl_->pending_joins;
    }

    retire_sessions(to_join, std::this_thread::get_id(), /*detach_self=*/false);

    std::lock_guard<std::mutex> lifecycle_lock(pimpl_->lifecycle_mutex);
    prune_retired_sessions(pimpl_->pending_joins);
}

bool NetworkMonitor::isOnline() const {
    bool online = pimpl_->core->polling_active.load(std::memory_order_acquire)
        ? pimpl_->core->last_state.load(std::memory_order_acquire)
        : pimpl_->core->check_os_network();
    DCC_TRACE(Network, "isOnline() = %s", online ? "true" : "false");
    return online;
}

} // namespace dcc
