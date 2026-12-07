#include "EngineStress.hpp"

#include <algorithm>
#include <chrono>
#include <exception>
#include <functional>
#include <string>
#include <thread>

#include "engine/EngineTypes.hpp"

namespace anasa
{
    std::string_view EngineStress::name() const
    {
        return "engine";
    }

    std::string_view EngineStress::description() const
    {
        return "Engine: command storm vs Scheduler, Executor workers, audio callback, snapshot reader";
    }

    StressResult EngineStress::run(const RaceCheckSettings& settings, int round)
    {
        using Clock = std::chrono::steady_clock;

        const Clock::time_point begin = Clock::now();
        std::mt19937 random(settings.seed + static_cast<unsigned>(round));

        const EngineSettings engineSettings = makeSettings(settings, round);
        const int totalFrames = TIMELINE_SECONDS * engineSettings.audio.sampleRate;

        FailureLog failures;
        StormCounters counters;
        std::atomic<bool> finished(false);

        Engine engine(engineSettings);

        engine.start();

        std::thread observer(&EngineStress::observe, std::ref(engine), totalFrames, std::cref(finished), std::ref(failures));

        // First half of the storm, then a full restart while the observer keeps reading.
        storm(engine, random, totalFrames, settings.durationMilliseconds / 2, counters, failures);

        engine.stop();
        engine.start();

        storm(engine, random, totalFrames, settings.durationMilliseconds / 2, counters, failures);

        // The engine must still make progress after the storm.
        if (!failures.failed())
            checkResume(engine, engineSettings, totalFrames, settings.timeoutMilliseconds, failures);

        // Odd rounds shut down from inside the pipeline: the Scheduler handles Stop and raises SharedState::stop.
        if (round % 2 == 1)
            postWithRetry(engine, {CommandType::Stop, 0, 0}, settings.timeoutMilliseconds);

        engine.stop();

        finished.store(true, std::memory_order_release);
        observer.join();

        try
        {
            engine.rethrowRenderFailure();
        }
        catch (const std::exception& exception)
        {
            failures.record(std::string("Engine reported a render failure: ") + exception.what());
        }

        // Metrics may be read only after stop(); reading them exercises that hand-off.
        const EngineMetrics metrics = engine.metrics();

        if (metrics.callbacks < 0 || metrics.underruns < 0 || metrics.underruns > metrics.callbacks)
            failures.record("Engine metrics are inconsistent: callbacks=" + std::to_string(metrics.callbacks) +
                            " underruns=" + std::to_string(metrics.underruns));

        StressResult result;
        result.passed = !failures.failed();
        result.failure = failures.first();
        result.operations = counters.posted;
        result.milliseconds = std::chrono::duration<double, std::milli>(Clock::now() - begin).count();

        return result;
    }

    EngineSettings EngineStress::makeSettings(const RaceCheckSettings& settings, int round)
    {
        EngineSettings engineSettings;

        engineSettings.timelineInSeconds = TIMELINE_SECONDS;
        engineSettings.render.workIterations = settings.workIterations;
        engineSettings.executor.workerCount = settings.workerCount;
        engineSettings.executor.renderTasksQueueCapacity = 4;
        engineSettings.scheduler.policyType = round % 2 == 0 ? SchedulingPolicyType::Priority : SchedulingPolicyType::Fifo;
        engineSettings.scheduler.commandQueueSlots = 16; // Small, so the full-queue path of post() is exercised too.

        return engineSettings;
    }

    void EngineStress::observe(Engine& engine, int totalFrames, const std::atomic<bool>& finished, FailureLog& failures)
    {
        int lastGeneration = 0;

        while (!finished.load(std::memory_order_acquire))
        {
            const PlaybackSnapshot snapshot = engine.playbackSnapshot();

            if (snapshot.generation < lastGeneration)
                failures.record("Playback generation went backwards: " + std::to_string(lastGeneration) + " -> " +
                                std::to_string(snapshot.generation));

            if (snapshot.nextUnconsumedFrame < 0 || snapshot.nextUnconsumedFrame > totalFrames)
                failures.record("Playback cursor left the timeline: " + std::to_string(snapshot.nextUnconsumedFrame));

            lastGeneration = snapshot.generation;

            try
            {
                engine.rethrowRenderFailure();
            }
            catch (const std::exception& exception)
            {
                failures.record(std::string("Engine reported a render failure: ") + exception.what());
            }

            std::this_thread::sleep_for(std::chrono::microseconds(200));
        }
    }

    Command EngineStress::randomCommand(std::mt19937& random, int totalFrames)
    {
        std::uniform_int_distribution<int> kind(0, 99);
        std::uniform_int_distribution<int> frame(0, totalFrames - 1);
        std::uniform_int_distribution<int> span(1, totalFrames / 8);

        const int selector = kind(random);
        const int first = frame(random);
        const int last = std::min(totalFrames - 1, first + span(random));

        if (selector < 20)
            return {CommandType::Play, 0, 0};

        if (selector < 30)
            return {CommandType::Pause, 0, 0};

        if (selector < 55)
            return {CommandType::Seek, first, 0};

        if (selector < 75)
            return {CommandType::SetViewport, first, last + 1};

        return {CommandType::Edit, first, last};
    }

    void EngineStress::storm(Engine& engine, std::mt19937& random, int totalFrames, int durationMilliseconds, StormCounters& counters,
                             const FailureLog& failures)
    {
        using Clock = std::chrono::steady_clock;

        const Clock::time_point end = Clock::now() + std::chrono::milliseconds(durationMilliseconds);
        std::uniform_int_distribution<int> gapMicroseconds(0, 1500);
        std::uniform_int_distribution<int> burst(1, 6);

        while (Clock::now() < end && !failures.failed())
        {
            // Bursts fill the command queue; gaps let the Scheduler fall asleep between them.
            const int burstLength = burst(random);

            for (int i = 0; i < burstLength; ++i)
            {
                if (engine.post(randomCommand(random, totalFrames)))
                    ++counters.posted;
                else
                    ++counters.rejected;
            }

            std::this_thread::sleep_for(std::chrono::microseconds(gapMicroseconds(random)));
        }
    }

    void EngineStress::checkResume(Engine& engine, const EngineSettings& engineSettings, int totalFrames, int timeoutMilliseconds,
                                   FailureLog& failures)
    {
        using Clock = std::chrono::steady_clock;

        const int resumeFrames = RESUME_BLOCKS * engineSettings.audio.audioBlockFrames;
        const int seekTarget = totalFrames / 4;

        if (!postWithRetry(engine, {CommandType::Seek, seekTarget, 0}, timeoutMilliseconds) ||
            !postWithRetry(engine, {CommandType::Play, 0, 0}, timeoutMilliseconds))
        {
            failures.record("The Scheduler stopped draining its command queue after the storm (lost wake-up?)");
            return;
        }

        const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(timeoutMilliseconds);

        while (Clock::now() < deadline)
        {
            const PlaybackSnapshot snapshot = engine.playbackSnapshot();

            // The cursor belongs to the latest stream and moved past the seek target.
            if (snapshot.cursorGeneration == snapshot.generation && snapshot.nextUnconsumedFrame >= seekTarget + resumeFrames)
                return;

            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        const PlaybackSnapshot snapshot = engine.playbackSnapshot();

        failures.record("Playback did not resume within " + std::to_string(timeoutMilliseconds) + " ms after Seek+Play (lost wake-up?): playing=" +
                        std::to_string(snapshot.playing) + " generation=" + std::to_string(snapshot.generation) +
                        " cursorGeneration=" + std::to_string(snapshot.cursorGeneration) +
                        " nextUnconsumedFrame=" + std::to_string(snapshot.nextUnconsumedFrame));
    }

    bool EngineStress::postWithRetry(Engine& engine, Command command, int timeoutMilliseconds)
    {
        using Clock = std::chrono::steady_clock;

        const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(timeoutMilliseconds);

        while (!engine.post(command))
        {
            if (Clock::now() >= deadline)
                return false;

            std::this_thread::sleep_for(std::chrono::microseconds(200));
        }

        return true;
    }

} // namespace anasa