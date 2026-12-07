#include "ExecutorStress.hpp"

#include <chrono>
#include <cmath>
#include <exception>
#include <functional>
#include <random>
#include <string>
#include <thread>

#include "execution/ExecutorSettings.hpp"
#include "execution/ExecutorTypes.hpp"
#include "render/Renderer.hpp"
#include "render/kernels/SyntheticRenderKernel.hpp"

namespace anasa
{
    ExecutorStress::SharedRun::SharedRun(int chunkCount)
        : versions(chunkCount)
    {
    }

    std::string_view ExecutorStress::name() const
    {
        return "executor";
    }

    std::string_view ExecutorStress::description() const
    {
        return "Executor: submit/popCompleted vs workers vs start()/stop() cycles";
    }

    StressResult ExecutorStress::run(const RaceCheckSettings& settings, int round)
    {
        using Clock = std::chrono::steady_clock;

        const Clock::time_point begin = Clock::now();
        const unsigned seed = settings.seed + static_cast<unsigned>(round);
        std::mt19937 random(seed);

        SharedRun shared(CHUNK_COUNT);
        SyntheticRenderKernel kernel(48000, settings.workIterations);
        Renderer renderer(kernel, shared.versions);

        ExecutorSettings executorSettings;
        executorSettings.workerCount = settings.workerCount;
        executorSettings.renderTasksQueueCapacity = 4; // Small, so submit() hits the full-queue path often.

        Executor executor(executorSettings, renderer, &shared.progress);

        executor.start();

        std::thread submitter(&ExecutorStress::submit, std::ref(shared), std::ref(executor), seed + 7u);

        const Clock::time_point stormEnd = begin + std::chrono::milliseconds(settings.durationMilliseconds);
        std::uniform_int_distribution<int> runMicroseconds(500, 20000);
        std::uniform_int_distribution<int> pauseMicroseconds(0, 2000);

        // Control thread: restart the pool repeatedly while the submitter keeps working.
        while (Clock::now() < stormEnd && !shared.failures.failed())
        {
            std::this_thread::sleep_for(std::chrono::microseconds(runMicroseconds(random)));

            try
            {
                executor.rethrowFailure();
            }
            catch (const std::exception& exception)
            {
                shared.failures.record(std::string("Executor reported a render failure: ") + exception.what());
            }

            executor.stop();
            shared.progress.notify(); // The submitter may be asleep waiting for a slot that no worker will free.

            std::this_thread::sleep_for(std::chrono::microseconds(pauseMicroseconds(random)));

            executor.start();
            shared.progress.notify();
        }

        // Let the last session finish some work so completion is observable.
        const Clock::time_point drainEnd = Clock::now() + std::chrono::milliseconds(settings.timeoutMilliseconds);

        while (shared.completedJobs.load(std::memory_order_acquire) == 0 && Clock::now() < drainEnd && !shared.failures.failed())
            std::this_thread::sleep_for(std::chrono::milliseconds(1));

        shared.finished.store(true, std::memory_order_release);
        shared.progress.notify();

        const Clock::time_point exitDeadline = Clock::now() + std::chrono::milliseconds(settings.timeoutMilliseconds);

        while (!shared.submitterExited.load(std::memory_order_acquire) && Clock::now() < exitDeadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));

        if (!shared.submitterExited.load(std::memory_order_acquire))
        {
            shared.failures.record("Lost wake-up: the submitter did not observe shutdown within the timeout");

            // Unblock it so the process can report and exit.
            while (!shared.submitterExited.load(std::memory_order_acquire))
            {
                shared.progress.notify();
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }

        submitter.join();
        executor.stop();

        try
        {
            executor.rethrowFailure();
        }
        catch (const std::exception& exception)
        {
            shared.failures.record(std::string("Executor reported a render failure: ") + exception.what());
        }

        if (shared.completedJobs.load(std::memory_order_acquire) == 0)
            shared.failures.record("No render job completed: workers made no progress");

        StressResult result;
        result.passed = !shared.failures.failed();
        result.failure = shared.failures.first();
        result.operations = shared.submittedTiles.load(std::memory_order_relaxed);
        result.milliseconds = std::chrono::duration<double, std::milli>(Clock::now() - begin).count();

        return result;
    }

    void ExecutorStress::submit(SharedRun& shared, Executor& executor, unsigned seed)
    {
        std::mt19937 random(seed);
        std::uniform_int_distribution<int> chunkDistribution(0, CHUNK_COUNT - 1);

        std::shared_ptr<RenderJob> job;
        int nextTile = 0;
        int nextChunk = 0;

        while (!shared.finished.load(std::memory_order_acquire))
        {
            // Same order as the Scheduler loop: epoch first, then every input.
            const unsigned observed = shared.progress.epoch();

            collect(shared, executor);

            // A stop() cancels queued and running jobs. Their remaining tiles will never run.
            if (job == nullptr || job->isCancelled())
            {
                job = makeJob(shared, nextChunk);
                nextChunk = (nextChunk + 1) % CHUNK_COUNT;
                nextTile = 0;
            }

            if (executor.submit({job, nextTile}))
            {
                shared.submittedTiles.fetch_add(1, std::memory_order_relaxed);

                if (++nextTile == job->layout.tilesPerChunk())
                    job.reset();

                // Edits invalidate chunks while workers render them (Scheduler role).
                if ((random() & 31u) == 0u)
                    shared.versions.bump(chunkDistribution(random));

                continue;
            }

            // Queue full or executor stopped: sleep until a worker or the control thread reports progress.
            shared.progress.waitForChange(observed);
        }

        collect(shared, executor);
        shared.submitterExited.store(true, std::memory_order_release);
    }

    void ExecutorStress::collect(SharedRun& shared, Executor& executor)
    {
        std::shared_ptr<RenderJob> completed;

        while (executor.popCompleted(completed))
        {
            const int remaining = completed->tilesRemaining.load(std::memory_order_acquire);

            if (remaining != 0)
                shared.failures.record("Completed job for chunk " + std::to_string(completed->chunk) + " still has " +
                                       std::to_string(remaining) + " tiles remaining");

            // Only uncancelled jobs promise fully written samples.
            if (!completed->isCancelled())
            {
                for (int channel = 0; channel < completed->samples.channelCount(); ++channel)
                {
                    for (const float sample : completed->samples[channel])
                    {
                        if (!std::isfinite(sample))
                        {
                            shared.failures.record("Completed job for chunk " + std::to_string(completed->chunk) +
                                                   " contains a non-finite sample");
                            break;
                        }
                    }
                }
            }

            shared.completedJobs.fetch_add(1, std::memory_order_release);
        }
    }

    std::shared_ptr<RenderJob> ExecutorStress::makeJob(SharedRun& shared, int chunk)
    {
        std::shared_ptr<RenderJob> job = std::make_shared<RenderJob>(CHANNEL_COUNT);

        job->chunk = chunk;
        job->version = shared.versions.get(chunk);

        return job;
    }

} // namespace anasa