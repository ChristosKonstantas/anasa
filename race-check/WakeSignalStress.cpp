#include "WakeSignalStress.hpp"

#include <chrono>
#include <functional>
#include <random>
#include <string>
#include <thread>

namespace anasa
{
    std::string_view WakeSignalStress::name() const
    {
        return "wake";
    }

    std::string_view WakeSignalStress::description() const
    {
        return "WakeSignal: N producers notify / 1 consumer waits, lost wake-up detection";
    }

    StressResult WakeSignalStress::run(const RaceCheckSettings& settings, int round)
    {
        using Clock = std::chrono::steady_clock;

        const Clock::time_point begin = Clock::now();
        const unsigned seed = settings.seed + static_cast<unsigned>(round);
        const int producerCount = settings.wakeProducers;
        const int items = settings.wakeItemsPerProducer;

        SharedRun shared;
        shared.lanes = std::vector<ProducerLane>(static_cast<std::size_t>(producerCount));

        for (ProducerLane& lane : shared.lanes)
            lane.values.assign(static_cast<std::size_t>(items), 0);

        std::vector<std::thread> producers;
        producers.reserve(static_cast<std::size_t>(producerCount));

        std::thread consumer(&WakeSignalStress::consume, std::ref(shared), items);

        for (int lane = 0; lane < producerCount; ++lane)
            producers.emplace_back(&WakeSignalStress::produce, std::ref(shared), lane, items, seed + static_cast<unsigned>(lane));

        shared.go.store(true, std::memory_order_release);

        for (std::thread& producer : producers)
            producer.join();

        // Every notify() has happened. A correct WakeSignal lets the consumer finish promptly.
        const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(settings.timeoutMilliseconds);

        while (!shared.consumerFinished.load(std::memory_order_acquire) && Clock::now() < deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));

        if (!shared.consumerFinished.load(std::memory_order_acquire))
        {
            shared.failures.record("Lost wake-up: the consumer is still waiting " + std::to_string(settings.timeoutMilliseconds) +
                                   " ms after every producer published and notified");

            // Try to release the stuck consumer so the run can report. If notify() itself is broken, the Watchdog ends the process.
            shared.abandon.store(true, std::memory_order_release);

            while (!shared.consumerFinished.load(std::memory_order_acquire))
            {
                shared.wake.notify();
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }

        consumer.join();

        StressResult result;
        result.passed = !shared.failures.failed();
        result.failure = shared.failures.first();
        result.operations = static_cast<long long>(producerCount) * items;
        result.milliseconds = std::chrono::duration<double, std::milli>(Clock::now() - begin).count();

        return result;
    }

    void WakeSignalStress::produce(SharedRun& shared, int lane, int items, unsigned seed)
    {
        std::mt19937 random(seed);
        ProducerLane& output = shared.lanes[static_cast<std::size_t>(lane)];

        while (!shared.go.load(std::memory_order_acquire))
            std::this_thread::yield();

        for (int item = 0; item < items; ++item)
        {
            output.values[static_cast<std::size_t>(item)] = valueFor(lane, item);

            // Publish, then notify: the order every real producer must follow.
            output.published.store(item + 1, std::memory_order_release);
            shared.wake.notify();

            // Bursts and pauses make the consumer alternate between busy passes and real sleeps.
            const unsigned pattern = random() & 255u;

            if (pattern == 0u)
                std::this_thread::sleep_for(std::chrono::microseconds(50));
            else if (pattern < 8u)
                std::this_thread::yield();
        }
    }

    void WakeSignalStress::consume(SharedRun& shared, int items)
    {
        const std::size_t laneCount = shared.lanes.size();
        std::vector<int> consumed(laneCount, 0);
        const long long expectedTotal = static_cast<long long>(laneCount) * items;
        long long total = 0;

        while (true)
        {
            // 1. Read the epoch before checking for work.
            const unsigned observed = shared.wake.epoch();

            // 2. Check every work source.
            for (std::size_t lane = 0; lane < laneCount; ++lane)
            {
                const int published = shared.lanes[lane].published.load(std::memory_order_acquire);

                for (int item = consumed[lane]; item < published; ++item)
                {
                    const long long value = shared.lanes[lane].values[static_cast<std::size_t>(item)];

                    if (value != valueFor(static_cast<int>(lane), item))
                    {
                        shared.failures.record("WakeSignal lane " + std::to_string(lane) + " item " + std::to_string(item) +
                                               " was read before it was published");
                    }
                }

                total += published - consumed[lane];
                consumed[lane] = published;
            }

            if (total == expectedTotal || shared.abandon.load(std::memory_order_acquire))
                break;

            // 3. Sleep until a notify() after step 1. A notify() during step 2 returns at once.
            shared.wake.waitForChange(observed);
        }

        shared.consumerFinished.store(true, std::memory_order_release);
    }

    long long WakeSignalStress::valueFor(int lane, int item)
    {
        return (static_cast<long long>(lane) << 32) ^ (static_cast<long long>(item) * 2654435761LL);
    }

} // namespace anasa