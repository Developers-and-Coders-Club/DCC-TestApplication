#include "network.h"
#include <chrono>

namespace dcc {

NetworkMonitor::NetworkMonitor() : pimpl_(std::make_unique<Impl>()) {}
NetworkMonitor::~NetworkMonitor() { stop(); }

void NetworkMonitor::Impl::poll_loop() {
    while (running.load()) {
        bool online = check_os_network();
        last_state.store(online);
        if (callback) callback(online);
        std::this_thread::sleep_for(std::chrono::milliseconds(interval_ms));
    }
}

// Stub: always returns false (offline). Real impl in Task 3.
bool NetworkMonitor::Impl::check_os_network() { return false; }

void NetworkMonitor::start(int interval_ms, Callback cb) {
    if (pimpl_->running) return;
    pimpl_->interval_ms = interval_ms;
    pimpl_->callback = std::move(cb);
    pimpl_->running = true;
    pimpl_->worker = std::thread(&Impl::poll_loop, pimpl_.get());
}

void NetworkMonitor::stop() {
    if (!pimpl_->running) return;
    pimpl_->running = false;
    if (pimpl_->worker.joinable()) pimpl_->worker.join();
}

bool NetworkMonitor::isOnline() const {
    return pimpl_->last_state.load();
}

} // namespace dcc