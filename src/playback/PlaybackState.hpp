#ifndef PLAYBACK_STATE_HPP
#define PLAYBACK_STATE_HPP

#include <atomic>

#include "utils/sync/WakeSignal.hpp"

namespace anasa
{
    /* ---------------------------------------------------------------------*/
    /*                Small cross-thread playback state.                    */
    /* ---------------------------------------------------------------------*/
    /* Scheduler writes transport and stream-reset information.             */
    /* AudioBlockProcessor reads it and publishes playback progress.        */ 
    /*                                                                      */ 
    /* This contains only atomics because Scheduler and AudioBlockProcessor */
    /* access these values concurrently without a mutex. schedulerWake is   */
    /* an atomic epoch as well, so notifying it never locks.                */
    /*----------------------------------------------------------------------*/
    struct SharedState
    {
        // Global engine-shutdown request. If true, engine threads must exit.
        std::atomic<bool> stop{false};

        // Controls whether the audio callback consumes blocks and advances the playback position. 
        // It is false while paused or rebuffering.
        std::atomic<bool> playing{false};

        /* Identifies the currently published audio stream. */
        // Seek and Edit increment it after establishing a new targetFrame.
        // AudioBlocks carry the generation that produced them, allowing the audio callback to reject blocks from an older stream.
        // This is *not* the same as a render-content version:
        //  - generation protects the published playback stream.
        //  - VersionTable protects rendered chunk contents.
        std::atomic<int> generation{1}; // increments by 1 when new stream begins at the seek target

        /* First frame expected when the current generation begins. */
        // It must be a valid audio-block boundary.
        // The Scheduler changes it during Seek or Edit before incrementing generation. 
        // The audio callback reads it when it detects that change.
        std::atomic<int> targetFrame{0};

        /* Consumer cursor: first timeline frame not yet consumed by the audio callback. */
        // AudioBlockProcessor is the only writer. After consuming or missing an n-frame block,
        // it advances this value by n.
        std::atomic<int> nextUnconsumedFrame{0};

        /* Identifies the generation to which nextUnconsumedFrame belongs. */
        // AudioBlockProcessor publishes nextUnconsumedFrame first, then this tag with release ordering.
        // The Scheduler may use the cursor only when this equals generation otherwise the
        // audio callback has not acknowledged the latest Seek or Edit and targetFrame is authoritative.
        std::atomic<int> audioCursorGeneration{1};


        /* Wakes the Scheduler thread instead of polling. */
        // Producers notify after publishing something the Scheduler must react to:
        //  - control thread: a posted command or a shutdown request.
        //  - AudioBlockProcessor: a consumed or discarded block (playhead moved, ready-queue slot freed).
        //  - Executor workers: a dequeued task (dispatch capacity freed) or a completed job.
        // The Scheduler is the only waiter.
        WakeSignal schedulerWake;
    };

} // namespace anasa

#endif // PLAYBACK_STATE_HPP