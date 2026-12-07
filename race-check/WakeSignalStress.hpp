#ifndef WAKE_SIGNAL_STRESS_HPP
#define WAKE_SIGNAL_STRESS_HPP

#include <atomic>
#include <vector>

#include "IStressScenario.hpp"
#include "FailureLog.hpp"
#include "utils/sync/WakeSignal.hpp"

namespace anasa
{
    /*---------------------------------------------------------------------------*/
    /*                       class WakeSignalStress                              */
    /*---------------------------------------------------------------------------*/
    /* Many producers publish items and notify one WakeSignal, exactly like the  */
    /* control thread, the audio callback and the Executor workers notify the    */
    /* Scheduler. One consumer follows the documented pattern:                   */
    /*   observed = epoch(); check every lane; waitForChange(observed);          */
    /*                                                                           */
    /* Checks:                                                                   */
    /*  - no lost wake-up: the consumer must see every item before the timeout.  */
    /*    If it is still asleep when all producers are done, a notify() was lost.*/
    /*  - every item value is intact (TSan checks the publication ordering).     */
    /*---------------------------------------------------------------------------*/
    class WakeSignalStress final : public IStressScenario
    {
    public:
        WakeSignalStress() = default;

        std::string_view name() const override;
        std::string_view description() const override;
        StressResult     run(const RaceCheckSettings& settings, int round) override;

    private:
        // One producer's output. values is plain memory published by the release store to published.
        struct ProducerLane
        {
            std::vector<long long> values;
            std::atomic<int>       published{0};
        };

        struct SharedRun
        {
            WakeSignal                wake;
            std::vector<ProducerLane> lanes;
            std::atomic<bool>         go{false};
            std::atomic<bool>         consumerFinished{false};
            std::atomic<bool>         abandon{false};
            FailureLog                failures;
        };

        static void      produce(SharedRun& shared, int lane, int items, unsigned seed);
        static void      consume(SharedRun& shared, int items);
        static long long valueFor(int lane, int item);
    };

} // namespace anasa

#endif // WAKE_SIGNAL_STRESS_HPP