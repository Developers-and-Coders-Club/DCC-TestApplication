#include "network.h"
#include "debug.h"
#include <chrono>
#include <fstream>
#include <string>
#include <vector>
#include <algorithm>

#if defined(_WIN32)
    #include <winsock2.h>
    #include <windows.h>
    #include <ws2ipdef.h>
    #include <iphlpapi.h>
    #include <netioapi.h>
    #pragma comment(lib, "iphlpapi.lib")
#elif defined(__APPLE__)
    #include <SystemConfiguration/SCNetworkReachability.h>
    #include <CoreFoundation/CoreFoundation.h>
#else
    // Linux
    #include <sys/socket.h>
    #include <net/if.h>
    #include <linux/rtnetlink.h>
    #include <unistd.h>
    #include <cstring>
    #include <dirent.h>
    #include <fstream>
#endif

namespace dcc {

NetworkMonitor::NetworkMonitor() : pimpl_(std::make_unique<Impl>()) {
    DCC_DEBUG(Network, "NetworkMonitor constructed");
}
NetworkMonitor::~NetworkMonitor() { 
    DCC_DEBUG(Network, "NetworkMonitor destroyed");
    stop(); 
}

void NetworkMonitor::Impl::poll_loop() {
    DCC_DEBUG(Network, "Poll loop started, interval=%dms", interval_ms);
    while (running.load()) {
        bool online = check_os_network();
        bool changed = (last_state.load() != online);
        last_state.store(online);
        if (callback) {
            DCC_TRACE(Network, "Network state changed: %s -> %s", 
                     changed ? (online ? "offline->online" : "online->offline") : "no change");
            callback(online);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(interval_ms));
    }
    DCC_DEBUG(Network, "Poll loop stopped");
}

// --- Platform-specific implementations ---

#if defined(_WIN32)

// Windows: Use GetAdaptersAddresses to check for active interfaces
bool NetworkMonitor::Impl::check_os_network() {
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

// macOS: Use SCNetworkReachability
bool NetworkMonitor::Impl::check_os_network() {
    // Check reachability to a known host (e.g., 8.8.8.8)
    // If we can reach it, we have network. If not, check if any interface is up.
    SCNetworkReachabilityRef reachability = SCNetworkReachabilityCreateWithName(nullptr, "8.8.8.8");
    if (!reachability) return false;
    
    SCNetworkReachabilityFlags flags;
    bool reachable = SCNetworkReachabilityGetFlags(reachability, &flags);
    CFRelease(reachability);
    
    if (!reachable) return false;
    
    // Check if reachable via WiFi or Ethernet (not just localhost)
    bool is_reachable = (flags & kSCNetworkReachabilityFlagsReachable) != 0;
    bool needs_connection = (flags & kSCNetworkReachabilityFlagsConnectionRequired) != 0;
    bool is_wwan = (flags & kSCNetworkReachabilityFlagsIsWWAN) != 0;
    
    // If reachable and no connection required (already connected), we're online
    return is_reachable && !needs_connection;
}

#else

// Linux: Check /sys/class/net for interfaces with carrier/operstate "up"
bool NetworkMonitor::Impl::check_os_network() {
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
    if (pimpl_->running) {
        DCC_WARN(Network, "NetworkMonitor already running, ignoring start()");
        return;
    }
    DCC_INFO(Network, "Starting network monitor (interval=%dms)", interval_ms);
    pimpl_->interval_ms = interval_ms;
    pimpl_->callback = std::move(cb);
    pimpl_->last_state.store(Impl::check_os_network());
    pimpl_->running = true;
    pimpl_->worker = std::thread(&Impl::poll_loop, pimpl_.get());
}

void NetworkMonitor::stop() {
    if (!pimpl_->running) {
        DCC_DEBUG(Network, "NetworkMonitor not running, ignoring stop()");
        return;
    }
    DCC_INFO(Network, "Stopping network monitor");
    pimpl_->running = false;
    if (pimpl_->worker.joinable()) pimpl_->worker.join();
}

bool NetworkMonitor::isOnline() const {
    bool online = pimpl_->last_state.load();
    DCC_TRACE(Network, "isOnline() = %s", online ? "true" : "false");
    return online;
}

} // namespace dcc