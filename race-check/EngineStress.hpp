#ifndef ENGINE_STRESS_HPP
#define ENGINE_STRESS_HPP

#include <atomic>
#include <random>

#include "IStressScenario.hpp"
#include "FailureLog.hpp"
#include "engine/Engine.hpp"
#include "engine/EngineSettings.hpp"
#include "scheduler/SchedulerTypes.hpp"

namespace anasa
{
    /*---------------------------------------------------------------------------*/
    /*                       class EngineStress                                  */
    /*---------------------------------------------------------------------------*/
    /* Runs the complete pipeline with every real thread:                        */
    /*  - Scheduler thread (event-driven, sleeping on SharedState::schedulerWake)*/
    /*  - Executor worker pool                                                   */
    /*  - AudioSimulator callback thread (AudioBlockProcessor + ready SpscQueue) */
    /*  - control thread: this scenario, posting a random command storm          */
    /*  - observer thread: polls playbackSnapshot() and rethrowRenderFailure()   */
    /*                                                                           */
    /* Each round alternates FIFO and Priority policies, restarts the engine in  */
    /* the middle of the storm, and ends either with Engine::stop() or with a    */
    /* posted Stop command.                                                      */
    /*                                                                           */
    /* Checks:                                                                   */
    /*  - snapshot values stay in range and generation never goes backwards.     */
    /*  - liveness after the storm: Seek + Play must resume playback within the  */
    /*    timeout. A lost Scheduler wake-up shows up here as a stall.            */
    /*  - no render failure is reported.                                         */
    /*---------------------------------------------------------------------------*/
    class EngineStress final : public IStressScenario
    {
    public:
        EngineStress() = default;

        std::string_view name() const override;
        std::string_view description() const override;
        StressResult     run(const RaceCheckSettings& settings, int round) override;

    private:
        static constexpr int TIMELINE_SECONDS = 4;
        static constexpr int RESUME_BLOCKS    = 16; // Blocks that must play after the liveness Seek.

        struct StormCounters
        {
            long long posted   = 0;
            long long rejected = 0; // Command queue full. Legal; the storm is faster than the Scheduler.
        };

        static EngineSettings makeSettings(const RaceCheckSettings& settings, int round);
        static void           observe(Engine& engine, int totalFrames, const std::atomic<bool>& finished, FailureLog& failures);
        static Command        randomCommand(std::mt19937& random, int totalFrames);
        static void           storm(Engine& engine, std::mt19937& random, int totalFrames, int durationMilliseconds, StormCounters& counters,
                                    const FailureLog& failures);
        static void           checkResume(Engine& engine, const EngineSettings& engineSettings, int totalFrames, int timeoutMilliseconds,
                                          FailureLog& failures);
        static bool           postWithRetry(Engine& engine, Command command, int timeoutMilliseconds);
    };

} // namespace anasa

#endif // ENGINE_STRESS_HPP