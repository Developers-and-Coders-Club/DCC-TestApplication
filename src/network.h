#pragma once
#include <functional>
#include <memory>
#include <atomic>
#include <thread>

namespace dcc {

class NetworkMonitor {
public:
    using Callback = std::function<void(bool is_online)>;

    NetworkMonitor();
    ~NetworkMonitor();

    // Start polling (interval_ms default 2000)
    void start(int interval_ms = 2000, Callback cb = nullptr);
    void stop();
    bool isOnline() const;

private:
    struct Impl {
        std::atomic<bool> running{false};
        std::thread worker;
        Callback callback;
        int interval_ms = 2000;
        std::atomic<bool> last_state{false};

        void poll_loop();
        static bool check_os_network();
    };
    std::unique_ptr<Impl> pimpl_;
};

} // namespace dcc