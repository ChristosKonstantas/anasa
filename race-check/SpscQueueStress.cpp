#include "SpscQueueStress.hpp"

#include <chrono>
#include <functional>
#include <string>
#include <thread>

namespace anasa
{
    std::string_view SpscQueueStress::name() const
    {
        return "spsc";
    }

    std::string_view SpscQueueStress::description() const
    {
        return "SpscQueue<AudioBlock>: 1 producer / 1 consumer through a 3-slot ring";
    }

    StressResult SpscQueueStress::run(const RaceCheckSettings& settings, int round)
    {
        using Clock = std::chrono::steady_clock;

        const Clock::time_point begin = Clock::now();
        const unsigned seed = settings.seed + static_cast<unsigned>(round);

        SpscQueue<AudioBlock> queue(QUEUE_SLOTS, CHANNEL_COUNT, BLOCK_FRAMES);
        std::atomic<bool> go(false);
        FailureLog failures;

        std::thread producer(&SpscQueueStress::produce, std::ref(queue), settings.queueItems, seed, std::cref(go), std::ref(failures));
        std::thread consumer(&SpscQueueStress::consume, std::ref(queue), settings.queueItems, seed + 1000u, std::cref(go), std::ref(failures));

        // Release both threads together to maximise overlap.
        go.store(true, std::memory_order_release);

        producer.join();
        consumer.join();

        StressResult result;
        result.passed = !failures.failed();
        result.failure = failures.first();
        result.operations = settings.queueItems;
        result.milliseconds = std::chrono::duration<double, std::milli>(Clock::now() - begin).count();

        return result;
    }

    void SpscQueueStress::produce(SpscQueue<AudioBlock>& queue, int items, unsigned seed, const std::atomic<bool>& go, FailureLog& failures)
    {
        std::mt19937 random(seed);

        while (!go.load(std::memory_order_acquire))
            std::this_thread::yield();

        for (int item = 0; item < items; ++item)
        {
            while (!queue.pushWith([item](AudioBlock& block) { fillBlock(block, item); }))
            {
                // The consumer stops on the first failure, so the ring may never drain again.
                if (failures.failed())
                    return;

                std::this_thread::yield();
            }

            maybeYield(random);
        }
    }

    void SpscQueueStress::consume(SpscQueue<AudioBlock>& queue, int items, unsigned seed, const std::atomic<bool>& go, FailureLog& failures)
    {
        std::mt19937 random(seed);

        while (!go.load(std::memory_order_acquire))
            std::this_thread::yield();

        for (int expected = 0; expected < items; ++expected)
        {
            const AudioBlock* block = queue.front();

            while (block == nullptr)
            {
                std::this_thread::yield();
                block = queue.front();
            }

            const bool headerMatches =
                block->generation == expected &&
                block->firstFrame == expected * BLOCK_FRAMES &&
                block->frameCount == BLOCK_FRAMES;

            if (!headerMatches)
            {
                failures.record("SpscQueue block " + std::to_string(expected) + " arrived with header generation=" +
                                std::to_string(block->generation) + " firstFrame=" + std::to_string(block->firstFrame));
                return;
            }

            for (int channel = 0; channel < CHANNEL_COUNT; ++channel)
            {
                for (int frame = 0; frame < BLOCK_FRAMES; ++frame)
                {
                    if (block->samples[channel][frame] != sampleFor(expected, channel, frame))
                    {
                        failures.record("SpscQueue block " + std::to_string(expected) + " has a torn sample at channel " +
                                        std::to_string(channel) + " frame " + std::to_string(frame));
                        return;
                    }
                }
            }

            // Copy-out is complete: only now may the producer reuse the slot.
            queue.pop();

            maybeYield(random);
        }

        if (!queue.isEmpty())
            failures.record("SpscQueue still holds blocks after every expected block was consumed");
    }

    void SpscQueueStress::fillBlock(AudioBlock& block, int item)
    {
        block.generation = item;
        block.firstFrame = item * BLOCK_FRAMES;
        block.frameCount = BLOCK_FRAMES;

        for (int channel = 0; channel < CHANNEL_COUNT; ++channel)
            for (int frame = 0; frame < BLOCK_FRAMES; ++frame)
                block.samples[channel][frame] = sampleFor(item, channel, frame);
    }

    float SpscQueueStress::sampleFor(int item, int channel, int frame)
    {
        // Exactly representable values, so equality comparison is valid.
        return static_cast<float>((item * 31 + channel * 7 + frame) % 4096);
    }

    void SpscQueueStress::maybeYield(std::mt19937& random)
    {
        // Occasional yields shift the interleaving between producer and consumer.
        if ((random() & 63u) == 0u)
            std::this_thread::yield();
    }

} // namespace anasa