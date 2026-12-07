#ifndef EXECUTOR_STRESS_HPP
#define EXECUTOR_STRESS_HPP

#include <atomic>
#include <memory>

#include "IStressScenario.hpp"
#include "FailureLog.hpp"
#include "execution/Executor.hpp"
#include "render/RenderTypes.hpp"
#include "render/VersionTable.hpp"
#include "utils/sync/WakeSignal.hpp"

namespace anasa
{
    /*---------------------------------------------------------------------------*/
    /*                       class ExecutorStress                                */
    /*---------------------------------------------------------------------------*/
    /* Drives Executor directly, with the same roles the Engine gives it:        */
    /*  - submitter thread (Scheduler role): the only caller of submit() and     */
    /*    popCompleted(). It sleeps on the progress WakeSignal when the bounded  */
    /*    queue is full and bumps chunk versions to invalidate running jobs.     */
    /*  - Executor workers: render tiles, notify progress.                       */
    /*  - control thread (Engine role): start()/stop() cycles at random          */
    /*    intervals while the submitter keeps submitting, which cancels queued   */
    /*    and running jobs mid-flight.                                           */
    /*                                                                           */
    /* Checks: completed jobs have no remaining tiles, render failures are       */
    /* never raised, the submitter never sleeps forever (lost wake-up) and at    */
    /* least one job completes.                                                  */
    /*---------------------------------------------------------------------------*/
    class ExecutorStress final : public IStressScenario
    {
    public:
        ExecutorStress() = default;

        std::string_view name() const override;
        std::string_view description() const override;
        StressResult     run(const RaceCheckSettings& settings, int round) override;

    private:
        static constexpr int CHUNK_COUNT   = 16;
        static constexpr int CHANNEL_COUNT = 2;

        struct SharedRun
        {
            explicit SharedRun(int chunkCount);

            VersionTable           versions;
            WakeSignal             progress;
            std::atomic<bool>      finished{false};
            std::atomic<bool>      submitterExited{false};
            std::atomic<long long> submittedTiles{0};
            std::atomic<long long> completedJobs{0};
            FailureLog             failures;
        };

        static void                       submit(SharedRun& shared, Executor& executor, unsigned seed);
        static void                       collect(SharedRun& shared, Executor& executor);
        static std::shared_ptr<RenderJob> makeJob(SharedRun& shared, int chunk);
    };

} // namespace anasa

#endif // EXECUTOR_STRESS_HPP