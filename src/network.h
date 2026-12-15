#pragma once
#include <functional>
#include <memory>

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
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
};

} // namespace dcc