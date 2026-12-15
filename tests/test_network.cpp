#include "network.h"
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <exception>
#include <future>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

namespace {

void check_true(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "FAIL (" << __FILE__ << ":" << line << "): " << expr << "\n";
        std::exit(1);
    }
}

#define DCC_TEST_CHECK(expr) check_true(static_cast<bool>(expr), #expr, __LINE__)

template <typename Fn>
void run_bounded(const char* name, std::chrono::milliseconds timeout, Fn&& fn) {
    auto done = std::make_shared<std::promise<void>>();
    std::shared_future<void> fut = done->get_future().share();
    std::thread runner([fn = std::forward<Fn>(fn), done]() mutable {
        try {
            fn();
            done->set_value();
        } catch (...) {
            done->set_exception(std::current_exception());
        }
    });

    if (fut.wait_for(timeout) != std::future_status::ready) {
        std::cerr << "FAIL: deadlock/timeout (" << timeout.count() << " ms) in " << name << "\n";
        std::exit(1);
    }
    runner.join();
    fut.get();
}

struct ThreadJoinGuard {
    std::thread& t;
    explicit ThreadJoinGuard(std::thread& th) noexcept : t(th) {}
    ~ThreadJoinGuard() {
        if (t.joinable()) {
            t.join();
        }
    }
    ThreadJoinGuard(const ThreadJoinGuard&) = delete;
    ThreadJoinGuard& operator=(const ThreadJoinGuard&) = delete;
};

} // namespace

int main() {
    // 1. Construct and destroy immediately without start()
    run_bounded("construct_destroy", std::chrono::milliseconds(2000), []() {
        dcc::NetworkMonitor nm;
        (void)nm.isOnline();
    });

    // 2. stop() before start() and repeated stop()
    run_bounded("stop_before_start", std::chrono::milliseconds(2000), []() {
        dcc::NetworkMonitor nm;
        nm.stop();
        nm.stop();
    });

    // 3. Repeated start() / stop() cycles, double start(), and fast wake on long interval
    run_bounded("start_stop_cycles", std::chrono::milliseconds(3000), []() {
        dcc::NetworkMonitor nm;
        for (int cycle = 0; cycle < 3; ++cycle) {
            std::atomic<int> calls{0};
            std::promise<void> first_call;
            auto first_call_fut = first_call.get_future();
            std::atomic<bool> notified{false};
            nm.start(50, [&](bool) {
                calls.fetch_add(1, std::memory_order_relaxed);
                if (!notified.exchange(true)) {
                    first_call.set_value();
                }
            });
            nm.start(50, nullptr); // ignored while running
            DCC_TEST_CHECK(first_call_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);
            (void)nm.isOnline();
            auto stop_t0 = std::chrono::steady_clock::now();
            nm.stop();
            auto stop_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - stop_t0).count();
            DCC_TEST_CHECK(calls.load() >= 1);
            DCC_TEST_CHECK(stop_ms < 500);
        }

        std::atomic<int> long_calls{0};
        std::promise<void> long_called;
        auto long_fut = long_called.get_future();
        std::atomic<bool> long_notified{false};
        nm.start(5000, [&](bool) {
            long_calls.fetch_add(1, std::memory_order_relaxed);
            if (!long_notified.exchange(true)) {
                long_called.set_value();
            }
        });
        DCC_TEST_CHECK(long_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);
        auto stop_t0 = std::chrono::steady_clock::now();
        nm.stop();
        auto stop_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - stop_t0).count();
        DCC_TEST_CHECK(long_calls.load() >= 1);
        DCC_TEST_CHECK(stop_ms < 1000);
    });

    // 4. Scenario 1: Callback calls stop() from worker thread itself + rapid stress test
    run_bounded("callback_calls_self_stop_stress", std::chrono::milliseconds(5000), []() {
        dcc::NetworkMonitor nm;
        for (int iter = 0; iter < 100; ++iter) {
            std::atomic<int> calls{0};
            std::promise<void> cb_finished;
            auto cb_fut = cb_finished.get_future();
            std::atomic<bool> notified{false};

            nm.start(10, [&](bool) {
                calls.fetch_add(1);
                nm.stop();
                if (!notified.exchange(true)) {
                    cb_finished.set_value();
                }
            });

            DCC_TEST_CHECK(cb_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);
            nm.stop();
            DCC_TEST_CHECK(calls.load() == 1);
        }

        std::atomic<int> second_calls{0};
        std::promise<void> second_called;
        auto second_fut = second_called.get_future();
        std::atomic<bool> second_notified{false};
        nm.start(30, [&](bool) {
            second_calls.fetch_add(1, std::memory_order_relaxed);
            if (!second_notified.exchange(true)) {
                second_called.set_value();
            }
        });
        DCC_TEST_CHECK(second_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);
        nm.stop();
        DCC_TEST_CHECK(second_calls.load() >= 1);
    });

    // 5. Scenario 2: External thread calls stop() while callback simultaneously calls stop(),
    //    plus multiple simultaneous external stop() callers exercising join_mutex & pending_joins cleanup
    run_bounded("simultaneous_external_and_callback_stop", std::chrono::milliseconds(5000), []() {
        for (int iter = 0; iter < 20; ++iter) {
            dcc::NetworkMonitor nm;
            std::promise<void> in_callback;
            std::promise<void> stopper_ready;
            std::promise<void> go;
            auto in_cb_fut = in_callback.get_future();
            auto stopper_ready_fut = stopper_ready.get_future();
            auto go_fut = go.get_future().share();
            std::atomic<bool> entered{false};

            nm.start(5000, [&](bool) {
                if (!entered.exchange(true)) {
                    in_callback.set_value();
                    go_fut.wait();
                    nm.stop();
                }
            });

            DCC_TEST_CHECK(in_cb_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);

            std::thread external_stopper([&]() {
                stopper_ready.set_value();
                go_fut.wait();
                nm.stop();
            });
            ThreadJoinGuard stopper_guard(external_stopper);
            DCC_TEST_CHECK(stopper_ready_fut.wait_for(std::chrono::milliseconds(1000)) == std::future_status::ready);

            go.set_value();
            external_stopper.join();
        }

        // Simultaneous external stop() threads racing on pending_joins and join_mutex
        for (int iter = 0; iter < 30; ++iter) {
            dcc::NetworkMonitor nm;
            std::promise<void> cb_entered;
            auto cb_fut = cb_entered.get_future();
            std::atomic<bool> entered{false};
            nm.start(5000, [&](bool) {
                if (!entered.exchange(true)) {
                    cb_entered.set_value();
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            });
            DCC_TEST_CHECK(cb_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);

            std::promise<void> go;
            auto go_fut = go.get_future().share();
            std::vector<std::thread> stoppers;
            for (int s = 0; s < 4; ++s) {
                stoppers.emplace_back([&nm, go_fut]() {
                    go_fut.wait();
                    nm.stop();
                });
            }
            go.set_value();
            for (auto& st : stoppers) {
                st.join();
            }
        }
    });

    // 6. Scenario 3: Concurrent start() and stop() calls across multiple threads
    run_bounded("concurrent_start_and_stop", std::chrono::milliseconds(4000), []() {
        dcc::NetworkMonitor nm;
        std::atomic<bool> done{false};
        std::vector<std::thread> threads;

        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&, t]() {
                for (int i = 0; i < 15 && !done.load(); ++i) {
                    if ((t + i) % 2 == 0) {
                        nm.start(20, [](bool) {});
                    } else {
                        nm.stop();
                    }
                    (void)nm.isOnline();
                }
            });
        }

        for (auto& th : threads) {
            th.join();
        }
        done.store(true);
        nm.stop();
    });

    // 7. Scenario 4a: Destroy NetworkMonitor externally while callback is executing
    run_bounded("destroy_while_callback_running", std::chrono::milliseconds(3000), []() {
        auto nm = std::make_unique<dcc::NetworkMonitor>();
        std::promise<void> in_callback;
        std::promise<void> release_callback;
        std::promise<void> destroy_started;
        std::promise<void> destroy_finished;
        auto in_cb_fut = in_callback.get_future();
        auto release_fut = release_callback.get_future().share();
        auto destroy_started_fut = destroy_started.get_future();
        auto destroy_finished_fut = destroy_finished.get_future();
        std::atomic<bool> callback_completed{false};
        std::atomic<bool> entered{false};

        nm->start(5000, [&](bool) {
            if (!entered.exchange(true)) {
                in_callback.set_value();
                release_fut.wait();
                callback_completed.store(true, std::memory_order_release);
            }
        });

        DCC_TEST_CHECK(in_cb_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);

        std::thread destroyer([&]() {
            destroy_started.set_value();
            nm.reset(); // Must block until callback completes before returning
            destroy_finished.set_value();
        });
        ThreadJoinGuard destroyer_guard(destroyer);

        DCC_TEST_CHECK(destroy_started_fut.wait_for(std::chrono::milliseconds(1000)) == std::future_status::ready);
        DCC_TEST_CHECK(destroy_finished_fut.wait_for(std::chrono::milliseconds(15)) == std::future_status::timeout);
        DCC_TEST_CHECK(!callback_completed.load(std::memory_order_acquire));

        release_callback.set_value();
        DCC_TEST_CHECK(destroy_finished_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);
        destroyer.join();
        DCC_TEST_CHECK(callback_completed.load(std::memory_order_acquire));
    });

    // 8. Scenario 4b: Self-destruction inside worker callback must not self-join/abort
    run_bounded("self_destroy_inside_callback", std::chrono::milliseconds(3000), []() {
        auto nm = std::make_shared<dcc::NetworkMonitor>();
        std::promise<void> destroyed;
        auto destroyed_fut = destroyed.get_future();
        std::atomic<bool> done{false};

        nm->start(50, [nm_weak = std::weak_ptr<dcc::NetworkMonitor>(nm), &destroyed, &done](bool) mutable {
            if (auto locked = nm_weak.lock()) {
                locked->stop();
            }
            if (!done.exchange(true)) {
                destroyed.set_value();
            }
        });

        DCC_TEST_CHECK(destroyed_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);
        nm.reset();

        // Direct self-destruction from inside callback on worker thread
        auto direct = std::make_shared<std::unique_ptr<dcc::NetworkMonitor>>(
            std::make_unique<dcc::NetworkMonitor>());
        auto* raw_direct = direct->get();
        auto self_destroyed = std::make_shared<std::promise<void>>();
        auto self_fut = self_destroyed->get_future();
        auto self_signaled = std::make_shared<std::atomic<bool>>(false);
        raw_direct->start(50, [direct, self_destroyed, self_signaled](bool) {
            if (*direct) {
                direct->reset();
                if (!self_signaled->exchange(true)) {
                    self_destroyed->set_value();
                }
            }
        });
        DCC_TEST_CHECK(self_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);
    });

    // 9. Exception thrown from callback must not terminate process
    run_bounded("callback_exception_isolated", std::chrono::milliseconds(3000), []() {
        dcc::NetworkMonitor nm;
        std::atomic<int> calls{0};
        std::promise<void> two_calls;
        auto two_fut = two_calls.get_future();
        std::atomic<bool> notified{false};
        nm.start(20, [&](bool) {
            const int n = calls.fetch_add(1);
            if (n == 0) {
                throw std::runtime_error("simulated callback error");
            }
            if (n >= 1 && !notified.exchange(true)) {
                two_calls.set_value();
            }
        });
        DCC_TEST_CHECK(two_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);
        nm.stop();
        DCC_TEST_CHECK(calls.load() >= 2);
    });

    // 10. Invalid interval_ms <= 0 must not busy-spin or crash
    run_bounded("invalid_interval_clamped", std::chrono::milliseconds(3000), []() {
        dcc::NetworkMonitor nm;
        std::atomic<int> calls{0};
        std::promise<void> called;
        auto called_fut = called.get_future();
        std::atomic<bool> notified{false};
        nm.start(0, [&](bool) {
            calls.fetch_add(1);
            if (!notified.exchange(true)) {
                called.set_value();
            }
        });
        DCC_TEST_CHECK(called_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);
        nm.stop();
        DCC_TEST_CHECK(calls.load() >= 1);
    });

    // 11. External stop() racing with start() must never overlap callbacks
    run_bounded("external_stop_start_no_callback_overlap", std::chrono::milliseconds(5000), []() {
        for (int iter = 0; iter < 20; ++iter) {
            dcc::NetworkMonitor nm;
            std::atomic<int> active_callbacks{0};
            std::atomic<bool> cb1_exited{false};
            std::atomic<bool> cb2_ran{false};
            std::promise<void> cb1_entered;
            std::promise<void> release_cb1;
            std::promise<void> cb2_entered;
            auto cb1_entered_fut = cb1_entered.get_future();
            auto release_cb1_fut = release_cb1.get_future().share();
            auto cb2_entered_fut = cb2_entered.get_future();
            std::atomic<bool> signaled_cb1{false};
            std::atomic<bool> signaled_cb2{false};

            nm.start(5000, [&](bool) {
                DCC_TEST_CHECK(active_callbacks.fetch_add(1, std::memory_order_acq_rel) == 0);
                if (!signaled_cb1.exchange(true)) {
                    cb1_entered.set_value();
                    release_cb1_fut.wait();
                }
                DCC_TEST_CHECK(active_callbacks.fetch_sub(1, std::memory_order_acq_rel) == 1);
                cb1_exited.store(true, std::memory_order_release);
            });

            DCC_TEST_CHECK(cb1_entered_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);

            auto cb2 = [&](bool) {
                DCC_TEST_CHECK(cb1_exited.load(std::memory_order_acquire));
                DCC_TEST_CHECK(active_callbacks.fetch_add(1, std::memory_order_acq_rel) == 0);
                cb2_ran.store(true, std::memory_order_release);
                if (!signaled_cb2.exchange(true)) {
                    cb2_entered.set_value();
                }
                DCC_TEST_CHECK(active_callbacks.fetch_sub(1, std::memory_order_acq_rel) == 1);
            };

            std::promise<void> stopper_ready;
            std::promise<void> starter_ready;
            std::promise<void> go;
            std::promise<void> start_returned;
            auto stopper_ready_fut = stopper_ready.get_future();
            auto starter_ready_fut = starter_ready.get_future();
            auto go_fut = go.get_future().share();
            auto start_returned_fut = start_returned.get_future();

            std::thread external_stopper([&]() {
                stopper_ready.set_value();
                go_fut.wait();
                nm.stop();
            });
            ThreadJoinGuard stopper_guard(external_stopper);

            std::thread external_starter([&]() {
                starter_ready.set_value();
                go_fut.wait();
                nm.start(10, cb2);
                start_returned.set_value();
            });
            ThreadJoinGuard starter_guard(external_starter);

            DCC_TEST_CHECK(stopper_ready_fut.wait_for(std::chrono::milliseconds(1000)) == std::future_status::ready);
            DCC_TEST_CHECK(starter_ready_fut.wait_for(std::chrono::milliseconds(1000)) == std::future_status::ready);
            go.set_value();

            // Wait briefly for concurrent start() to either block behind stop() or be ignored
            (void)start_returned_fut.wait_for(std::chrono::milliseconds(5));
            // While cb1 holds release_cb1_fut, cb2 must never execute concurrently
            DCC_TEST_CHECK(!cb2_ran.load(std::memory_order_acquire));

            release_cb1.set_value();
            external_stopper.join();
            external_starter.join();
            DCC_TEST_CHECK(cb1_exited.load(std::memory_order_acquire));

            // If starter acquired lifecycle_mutex before stopper and was ignored, start Session 2 now
            if (!cb2_ran.load(std::memory_order_acquire)) {
                nm.start(10, cb2);
            }
            DCC_TEST_CHECK(cb2_entered_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);
            DCC_TEST_CHECK(cb2_ran.load(std::memory_order_acquire));
            nm.stop();
        }
    });

    // 12. Callback calling stop() then start() must not deadlock or overlap callbacks
    run_bounded("callback_stop_then_start_no_overlap", std::chrono::milliseconds(5000), []() {
        for (int iter = 0; iter < 25; ++iter) {
            dcc::NetworkMonitor nm;
            std::atomic<int> active_callbacks{0};
            std::atomic<bool> cb1_exited{false};
            std::atomic<bool> cb2_ran{false};
            std::promise<void> cb2_scheduled;
            std::promise<void> release_cb1;
            std::promise<void> cb2_entered;
            auto cb2_scheduled_fut = cb2_scheduled.get_future();
            auto release_cb1_fut = release_cb1.get_future().share();
            auto cb2_fut = cb2_entered.get_future();
            std::atomic<bool> signaled_cb1{false};
            std::atomic<bool> signaled_cb2{false};

            nm.start(5000, [&](bool) {
                DCC_TEST_CHECK(active_callbacks.fetch_add(1, std::memory_order_acq_rel) == 0);
                if (!signaled_cb1.exchange(true)) {
                    nm.stop();
                    nm.start(10, [&](bool) {
                        DCC_TEST_CHECK(cb1_exited.load(std::memory_order_acquire));
                        DCC_TEST_CHECK(active_callbacks.fetch_add(1, std::memory_order_acq_rel) == 0);
                        cb2_ran.store(true, std::memory_order_release);
                        if (!signaled_cb2.exchange(true)) {
                            cb2_entered.set_value();
                        }
                        DCC_TEST_CHECK(active_callbacks.fetch_sub(1, std::memory_order_acq_rel) == 1);
                    });
                    cb2_scheduled.set_value();
                    release_cb1_fut.wait();
                    DCC_TEST_CHECK(!cb2_ran.load(std::memory_order_acquire));
                }
                DCC_TEST_CHECK(active_callbacks.fetch_sub(1, std::memory_order_acq_rel) == 1);
                cb1_exited.store(true, std::memory_order_release);
            });

            DCC_TEST_CHECK(cb2_scheduled_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);
            // Session 2 must remain blocked on predecessor exit until cb1 is released and exits
            DCC_TEST_CHECK(cb2_fut.wait_for(std::chrono::milliseconds(5)) == std::future_status::timeout);
            DCC_TEST_CHECK(!cb2_ran.load(std::memory_order_acquire));

            release_cb1.set_value();
            DCC_TEST_CHECK(cb2_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);
            DCC_TEST_CHECK(cb2_ran.load(std::memory_order_acquire));
            nm.stop();
        }
    });

    // 13. Many concurrent start()/stop() callers must never deadlock or overlap callbacks
    run_bounded("concurrent_start_stop_session_exclusivity", std::chrono::milliseconds(5000), []() {
        dcc::NetworkMonitor nm;
        std::atomic<int> active_callbacks{0};
        std::promise<void> go;
        auto go_fut = go.get_future().share();
        std::vector<std::thread> threads;
        threads.reserve(6);

        for (int t = 0; t < 6; ++t) {
            threads.emplace_back([&, t, go_fut]() {
                go_fut.wait();
                for (int i = 0; i < 20; ++i) {
                    if ((t + i) % 2 == 0) {
                        nm.start(10, [&](bool) {
                            DCC_TEST_CHECK(active_callbacks.fetch_add(1, std::memory_order_acq_rel) == 0);
                            std::this_thread::yield();
                            DCC_TEST_CHECK(active_callbacks.fetch_sub(1, std::memory_order_acq_rel) == 1);
                        });
                    } else {
                        nm.stop();
                    }
                    (void)nm.isOnline();
                }
            });
        }

        go.set_value();
        for (auto& th : threads) {
            th.join();
        }
        nm.stop();
        DCC_TEST_CHECK(active_callbacks.load(std::memory_order_acquire) == 0);
    });

    // 14. Stopping or destroying monitor while new worker waits for predecessor exits safely
    run_bounded("stop_and_destroy_while_worker_waits_for_predecessor", std::chrono::milliseconds(5000), []() {
        // 14a. Callback does stop() -> start(cb2) -> stop(): cb2 must wake, exit, and never invoke
        {
            dcc::NetworkMonitor nm;
            std::atomic<int> cb2_calls{0};
            std::promise<void> cb1_done;
            auto cb1_done_fut = cb1_done.get_future();
            std::atomic<bool> signaled{false};

            nm.start(5000, [&](bool) {
                if (!signaled.exchange(true)) {
                    nm.stop();
                    nm.start(10, [&](bool) {
                        cb2_calls.fetch_add(1);
                    });
                    nm.stop();
                    cb1_done.set_value();
                }
            });

            DCC_TEST_CHECK(cb1_done_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);
            nm.stop();
            DCC_TEST_CHECK(cb2_calls.load() == 0);
        }

        // 14b. Callback self-destroys monitor after stop() -> start(cb2)
        {
            auto direct = std::make_shared<std::unique_ptr<dcc::NetworkMonitor>>(
                std::make_unique<dcc::NetworkMonitor>());
            auto* raw = direct->get();
            auto cb2_calls = std::make_shared<std::atomic<int>>(0);
            auto destroyed = std::make_shared<std::promise<void>>();
            auto destroyed_fut = destroyed->get_future();
            auto signaled = std::make_shared<std::atomic<bool>>(false);

            raw->start(5000, [direct, raw, cb2_calls, destroyed, signaled](bool) {
                if (!signaled->exchange(true)) {
                    raw->stop();
                    raw->start(10, [cb2_calls](bool) {
                        cb2_calls->fetch_add(1);
                    });
                    direct->reset();
                    destroyed->set_value();
                }
            });

            DCC_TEST_CHECK(destroyed_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);
            DCC_TEST_CHECK(cb2_calls->load() == 0);
        }

        // 14c. External thread destroys monitor while cb2's worker waits for cb1 to finish
        {
            auto nm = std::make_unique<dcc::NetworkMonitor>();
            std::atomic<int> active_callbacks{0};
            std::promise<void> cb1_restarted;
            std::promise<void> release_cb1;
            std::promise<void> destroy_started;
            std::promise<void> destroy_finished;
            auto restarted_fut = cb1_restarted.get_future();
            auto release_fut = release_cb1.get_future().share();
            auto destroy_started_fut = destroy_started.get_future();
            auto destroy_finished_fut = destroy_finished.get_future();
            std::atomic<bool> signaled{false};

            nm->start(5000, [&](bool) {
                DCC_TEST_CHECK(active_callbacks.fetch_add(1, std::memory_order_acq_rel) == 0);
                if (!signaled.exchange(true)) {
                    nm->stop();
                    nm->start(10, [&](bool) {
                        DCC_TEST_CHECK(active_callbacks.fetch_add(1, std::memory_order_acq_rel) == 0);
                        DCC_TEST_CHECK(active_callbacks.fetch_sub(1, std::memory_order_acq_rel) == 1);
                    });
                    cb1_restarted.set_value();
                    release_fut.wait();
                }
                DCC_TEST_CHECK(active_callbacks.fetch_sub(1, std::memory_order_acq_rel) == 1);
            });

            DCC_TEST_CHECK(restarted_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);
            std::thread destroyer([&]() {
                destroy_started.set_value();
                nm.reset();
                destroy_finished.set_value();
            });
            ThreadJoinGuard destroyer_guard(destroyer);
            DCC_TEST_CHECK(destroy_started_fut.wait_for(std::chrono::milliseconds(1000)) == std::future_status::ready);
            DCC_TEST_CHECK(destroy_finished_fut.wait_for(std::chrono::milliseconds(10)) == std::future_status::timeout);
            release_cb1.set_value();
            DCC_TEST_CHECK(destroy_finished_fut.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready);
            destroyer.join();
            DCC_TEST_CHECK(active_callbacks.load(std::memory_order_acquire) == 0);
        }
    });

    std::cout << "SUCCESS: NetworkMonitor concurrency and lifecycle tests passed.\n";
    return 0;
}
