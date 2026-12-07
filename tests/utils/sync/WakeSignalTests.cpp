#include <atomic>
#include <chrono>
#include <thread>

#include <catch2/catch_test_macros.hpp>

#include "utils/sync/WakeSignal.hpp"
#include "functions/Functions.hpp"

namespace anasa
{
    using namespace std::chrono_literals;

    TEST_CASE("WakeSignal: notify advances the epoch")
    {
        WakeSignal signal;
        const unsigned observedEpoch = signal.epoch();

        signal.notify();

        REQUIRE(signal.epoch() != observedEpoch);
    }

    TEST_CASE("WakeSignal: wait returns at once after an earlier notify")
    {
        WakeSignal signal;
        const unsigned observedEpoch = signal.epoch();

        // A notify between reading the epoch and waiting must not be lost.
        signal.notify();
        signal.waitForChange(observedEpoch);

        REQUIRE(signal.epoch() != observedEpoch);
    }

    TEST_CASE("WakeSignal: notify wakes a blocked waiter")
    {
        WakeSignal signal;
        std::atomic<bool> woke{false};
        const unsigned observedEpoch = signal.epoch();

        std::thread waiter([&]
        {
            signal.waitForChange(observedEpoch);
            woke.store(true, std::memory_order_release);
        });

        std::this_thread::sleep_for(20ms);
        REQUIRE_FALSE(woke.load(std::memory_order_acquire));

        signal.notify();

        REQUIRE(functions::waitUntil([&]{return woke.load(std::memory_order_acquire);}));
        waiter.join();
    }
} // namespace anasa