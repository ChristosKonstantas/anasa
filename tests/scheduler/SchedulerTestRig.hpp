#ifndef SCHEDULER_TEST_RIG_HPP
#define SCHEDULER_TEST_RIG_HPP

#include <cassert>

#include "scheduler/Scheduler.hpp"
#include "render/Renderer.hpp"
#include "render/kernels/SyntheticRenderKernel.hpp"
#include "execution/Executor.hpp"

namespace anasa
{
    class SchedulerTestRig
    {
    public:
        static constexpr int CHUNK_COUNT = 16;
        static constexpr int TOTAL_FRAMES = CHUNK_COUNT * CHUNK_FRAMES;

        explicit SchedulerTestRig(SchedulingPolicyType policy = SchedulingPolicyType::Priority, int channelCount = 1)
            :   audioSettings(makeAudioSettings(channelCount)),
                renderSettings(makeRenderSettings()),
                schedulerSettings(makeSchedulerSettings(policy)),
                executorSettings(makeExecutorSettings()),
                sharedState(),
                versionTable(CHUNK_COUNT),
                readyAudioQueue(READY_AUDIO_QUEUE_SLOTS, audioSettings.channelCount, audioSettings.audioBlockFrames),
                renderKernel(audioSettings.sampleRate, renderSettings.workIterations),
                renderer(renderKernel, versionTable),
                executor(executorSettings, renderer, &sharedState.schedulerWake),
                scheduler(schedulerSettings, audioSettings, renderSettings, TOTAL_FRAMES, sharedState, 
                          versionTable, executor, readyAudioQueue)
        {
        }

        ~SchedulerTestRig()
        {
            scheduler.stop();
            executor.stop();
        }

        void start()
        {
            executor.start();
            scheduler.start();
        }

        void stop()
        {
            scheduler.stop();
            executor.stop();
        }

        // These helpers require a stopped scheduler and run on the test thread.
        static void handleCommand(Scheduler& scheduler, Command command)
        {
            assert(!scheduler._started);
            scheduler.handleCommand(command);
        }

        static void runIteration(Scheduler& scheduler)
        {
            assert(!scheduler._started);
            scheduler.collectFinishedJobs();
            scheduler.feedAudioQueue();
            scheduler.updateBackgroundAdmission();
            scheduler.scheduleRenderJobs();
            scheduler.dispatchPendingTiles();
        }

        static int pendingTileCount(const Scheduler& scheduler)
        {
            assert(!scheduler._started);
            return static_cast<int>(scheduler._pendingTiles.size());
        }

        AudioSettings audioSettings;
        RenderSettings renderSettings;
        SchedulerSettings schedulerSettings;
        ExecutorSettings executorSettings;

        SharedState sharedState;
        VersionTable versionTable;
        SpscQueue<AudioBlock> readyAudioQueue;

        SyntheticRenderKernel renderKernel;
        Renderer renderer;
        Executor executor;
        Scheduler scheduler;

    private:
        static AudioSettings makeAudioSettings(int channelCount)
        {
            AudioSettings settings;

            settings.sampleRate = 48000;
            settings.audioBlockFrames = 128;
            settings.channelCount = channelCount;
            
            return settings;
        }

        static RenderSettings makeRenderSettings()
        {
            RenderSettings settings;

            settings.contextFrames = 0;
            settings.workIterations = 0;

            return settings;
        }

        static SchedulerSettings makeSchedulerSettings(SchedulingPolicyType policy)
        {
            SchedulerSettings settings;

            settings.policyType = policy;
            settings.commandQueueSlots = 32;
            settings.prebufferBlocks = 1;
            settings.lowWaterBlocks = 1;
            settings.highWaterBlocks = 4;
            settings.urgentChunks = 2;
            settings.maxPendingTiles = 64;
            settings.urgentReservedTiles = TILES_PER_CHUNK;
            settings.rebufferOnEdit = true;

            return settings;
        }

        static ExecutorSettings makeExecutorSettings()
        {
            ExecutorSettings settings;

            settings.workerCount = 2;
            settings.renderTasksQueueCapacity = 8;

            return settings;
        }
    };

}// namespace anasa

#endif // SCHEDULER_TEST_RIG_HPP