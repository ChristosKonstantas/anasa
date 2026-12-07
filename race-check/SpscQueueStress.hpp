#ifndef SPSC_QUEUE_STRESS_HPP
#define SPSC_QUEUE_STRESS_HPP

#include <atomic>
#include <random>

#include "IStressScenario.hpp"
#include "FailureLog.hpp"
#include "audio/AudioTypes.hpp"
#include "utils/queues/SpscQueue.hpp"

namespace anasa
{
    /*---------------------------------------------------------------------------*/
    /*                       class SpscQueueStress                               */
    /*---------------------------------------------------------------------------*/
    /* One producer and one consumer move AudioBlocks through a tiny             */
    /* SpscQueue, the same type that carries ready audio from the Scheduler to   */
    /* the audio callback. The ring is 3 slots so the counters lap it constantly.*/
    /*                                                                           */
    /* Checks: order, header fields and every sample of every block.             */
    /* A torn or early read shows up as a value mismatch; TSan additionally      */
    /* reports the unsynchronized slot access itself.                            */
    /*---------------------------------------------------------------------------*/
    class SpscQueueStress final : public IStressScenario
    {
    public:
        SpscQueueStress() = default;

        std::string_view name() const override;
        std::string_view description() const override;
        StressResult     run(const RaceCheckSettings& settings, int round) override;

    private:
        static constexpr int QUEUE_SLOTS    = 3;
        static constexpr int CHANNEL_COUNT  = 2;
        static constexpr int BLOCK_FRAMES   = 32;

        static void  produce(SpscQueue<AudioBlock>& queue, int items, unsigned seed, const std::atomic<bool>& go, FailureLog& failures);
        static void  consume(SpscQueue<AudioBlock>& queue, int items, unsigned seed, const std::atomic<bool>& go, FailureLog& failures);
        static void  fillBlock(AudioBlock& block, int item);
        static float sampleFor(int item, int channel, int frame);
        static void  maybeYield(std::mt19937& random);
    };

} // namespace anasa

#endif // SPSC_QUEUE_STRESS_HPP