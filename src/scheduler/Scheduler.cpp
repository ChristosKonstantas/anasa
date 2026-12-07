#include "scheduler/Scheduler.hpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

#include "playback/PlaybackTimeline.hpp"
#include "render/RenderConstants.hpp"
#include "render/RenderFrameUtils.hpp"
#include "scheduler/policies/SchedulingPolicyFactory.hpp"
namespace anasa
{
    Scheduler::Scheduler(const SchedulerSettings& schedulerSettings, const AudioSettings& audioSettings, const RenderSettings& renderSettings,
                         int totalFrames, SharedState& sharedState, VersionTable& versionTable, IRenderExecutor& executor, SpscQueue<AudioBlock>& readyAudioQueue)
        : _layout(renderSettings.layout),
          _settings(schedulerSettings),
          _audioBlockFrames(audioSettings.audioBlockFrames),
          _channelCount(audioSettings.channelCount),
          _contextFrames(renderSettings.contextFrames),
          _totalFrames(totalFrames),
          _chunkCount(versionTable.count()),
          _sharedState(sharedState),
          _playbackProtocol(totalFrames, sharedState),
          _playbackController(schedulerSettings.prebufferBlocks, schedulerSettings.rebufferOnEdit, sharedState.playing),
          _backgroundGate(schedulerSettings.lowWaterBlocks, schedulerSettings.highWaterBlocks),
          _versionTable(versionTable),
          _executor(executor),
          _audioPublisher(_audioBlockFrames, _channelCount, _totalFrames, readyAudioQueue, _layout),
          _commandQueue(validateCommandQueueSlots(schedulerSettings.commandQueueSlots)),
          _pendingTiles(SchedulingPolicyCompare(createSchedulingPolicy(schedulerSettings.policyType)), makeReservedTileStorage(_settings.maxPendingTiles)),
          _reclassificationBuffer(makeReservedTileStorage(_settings.maxPendingTiles)),
          _cache(_channelCount, _totalFrames, _versionTable, _layout),
          _activeJobs(_channelCount, _chunkCount, _layout),
          _stopRequested(false),
          _started(false),
          _pendingClassificationsDirty(true),
          _viewportFirstFrame(0),
          _viewportLastFrame(0),
          _lastClassifiedPlayheadChunk(-1),
          _lastClassifiedUrgentChunkEnd(-1),
          _timelineScanCursorInChunks(0),
          _timelineScanIdleChunks(0),
          _nextTileSequence(0)
    {

        if (audioSettings.sampleRate <= 0)
            throw std::invalid_argument("sampleRate must be greater than zero");

        if (_contextFrames < 0)
            throw std::invalid_argument("contextFrames must not be negative");

        if (_settings.urgentChunks <= 0)
            throw std::invalid_argument("urgentChunks must be greater than zero");

        if (_settings.maxPendingTiles <= 0)
            throw std::invalid_argument("maxPendingTiles must be greater than zero");

        if (_settings.maxPendingTiles < _layout.tilesPerChunk())
            throw std::invalid_argument("maxPendingTiles must hold at least one complete chunk");

        if (_settings.urgentReservedTiles < 0 || _settings.urgentReservedTiles > _settings.maxPendingTiles)
            throw std::invalid_argument("urgentReservedTiles must be between zero and maxPendingTiles");
        
        const int readyQueueCapacity = static_cast<int>(readyAudioQueue.capacity());

        if (_settings.prebufferBlocks > readyQueueCapacity)
            throw std::invalid_argument("prebufferBlocks exceeds ready-audio queue capacity");
        
        if (_settings.highWaterBlocks > readyQueueCapacity)
            throw std::invalid_argument("highWaterBlocks exceeds ready-audio queue capacity");

        if (_settings.urgentReservedTiles < _layout.tilesPerChunk())
            throw std::invalid_argument("urgentReservedTiles must hold one complete chunk");

        _viewportLastFrame = audioSettings.sampleRate > _totalFrames / 2 ? _totalFrames : 2 * audioSettings.sampleRate;
    }

    Scheduler::~Scheduler()
    {
        stop();
    }

    std::size_t Scheduler::validateCommandQueueSlots(int commandQueueSlots)
    {
        if (commandQueueSlots <= 0)
            throw std::invalid_argument("commandQueueSlots must be greater than zero");

        return static_cast<std::size_t>(commandQueueSlots);
    }

    std::vector<PendingRenderTile> Scheduler::makeReservedTileStorage(int capacity)
    {
        if (capacity <= 0)
            throw std::invalid_argument("capacity must be greater than zero");

        std::vector<PendingRenderTile> storage;
        storage.reserve(static_cast<std::size_t>(capacity));
        return storage;
    }

    void Scheduler::start()
    {
        if (_started)
            return;

        _stopRequested.store(false, std::memory_order_release);
        _playbackController.resetPlayRequest();
        _backgroundGate.reset();
        _pendingClassificationsDirty = true;
        _lastClassifiedPlayheadChunk = -1;
        _lastClassifiedUrgentChunkEnd = -1;
        _timelineScanIdleChunks = 0;
        _audioPublisher.reset(_playbackProtocol.currentFrame());
        
        _started = true;

        try
        {
            _schedulerThread = std::thread([this]{schedulerLoop();});
        }
        catch (...)
        {
            _stopRequested.store(true, std::memory_order_release);
            _started = false;
            throw;
        }
    }

    void Scheduler::stop()
    {
        if (!_started)
            return;

        _stopRequested.store(true, std::memory_order_release);
        _sharedState.schedulerWake.notify();

        if (_schedulerThread.joinable())
            _schedulerThread.join();

        while (!_pendingTiles.empty())
        {
            const PendingRenderTile& tile = _pendingTiles.top();

            if (tile.job != nullptr)
                tile.job->cancel();

            _pendingTiles.pop();
        }
        
        while (!_commandQueue.isEmpty())
            _commandQueue.pop();

        _activeJobs.cancelAll();

        _playbackController.resetPlayRequest();
        _backgroundGate.reset();
        _timelineScanCursorInChunks = 0;
        _timelineScanIdleChunks = 0;
        _nextTileSequence = 0;
        _started = false;
        _pendingClassificationsDirty = true;
        _lastClassifiedPlayheadChunk = -1;
    }

    bool Scheduler::post(Command command)
    {
        if (!_started)
            return false;

        if (_stopRequested.load(std::memory_order_acquire))
            return false;

        if (_sharedState.stop.load(std::memory_order_acquire))
            return false;

        if (!_commandQueue.pushWith([command](Command& destination){destination = command;}))
            return false;

        _sharedState.schedulerWake.notify();
        return true;
    }

    void Scheduler::schedulerLoop()
    {
        while (!shutdownRequested())
        {
            // Read the epoch before checking any input: a notify() during this pass must not be lost.
            const unsigned observedWakeEpoch = _sharedState.schedulerWake.epoch();

            readCommands();

            if (shutdownRequested())
                break;
            
            collectFinishedJobs();
            feedAudioQueue();
            updateBackgroundAdmission();
            const bool timelineScanIncomplete = scheduleRenderJobs();
            dispatchPendingTiles();

            // The scan budget bounds each pass, so unchecked chunks need another pass without an external event.
            if (timelineScanIncomplete)
                continue;

            _sharedState.schedulerWake.waitForChange(observedWakeEpoch);
        }
        
        _playbackController.pause();
    }

    void Scheduler::readCommands()
    {
        while (true)
        {
            const Command* queuedCommand = _commandQueue.front();

            if (queuedCommand == nullptr)
                break;

            Command command = *queuedCommand;
            _commandQueue.pop();

            handleCommand(command);

            if (shutdownRequested())
                break;
        }
    }

    void Scheduler::handleCommand(Command command)
    {
        switch (command.type)
        {
            case CommandType::Play:
            {
                if (_playbackController.requestPlay())
                    _pendingClassificationsDirty = true;

                break;
            }

            case CommandType::Pause:
            {
                if (_playbackController.pause())
                    _pendingClassificationsDirty = true;

                break;
            }

            case CommandType::Seek:
            {
                const int target = alignFrameToAudioBlock(clampTimelineFrame(command.firstFrame, _totalFrames), _audioBlockFrames);

                beginAudioGeneration(target, true);

                _pendingClassificationsDirty = true;

                break;
            }

            case CommandType::SetViewport:
            {
                _viewportFirstFrame = clampTimelineBoundary(command.firstFrame, _totalFrames);

                _viewportLastFrame = clampTimelineBoundary(std::max(command.firstFrame, command.lastFrame), _totalFrames);

                _pendingClassificationsDirty = true;
                break;
            }

            case CommandType::Edit:
            {
                invalidateVersions(command.firstFrame, command.lastFrame);

                beginAudioGeneration(_playbackProtocol.currentFrame(), _playbackController.shouldRebufferOnEdit());
                break;
            }

            case CommandType::Stop:
            {
                _sharedState.stop.store(true, std::memory_order_release);
                _stopRequested.store(true, std::memory_order_release);
                break;
            }
        }
    }

    void Scheduler::collectFinishedJobs()
    {
        std::shared_ptr<RenderJob> job;

        while (_executor.popCompleted(job))
        {
            const bool stored = _activeJobs.finish(job) && _cache.store(job->chunk, job->version, job->samples);

            // A cancelled, failed or outdated job leaves its chunk unrendered: the timeline scan must revisit it.
            if (!stored)
                _timelineScanIdleChunks = 0;
        }
    }

    void Scheduler::feedAudioQueue()
    {
        const int nextUnconsumedFrame = _playbackProtocol.currentFrame();

        if (nextUnconsumedFrame >= _totalFrames)
        {
            _audioPublisher.reset(_totalFrames);

            if (_playbackController.pause())
                _pendingClassificationsDirty = true;

            return;
        }

        const int generation = _sharedState.generation.load(std::memory_order_acquire);
        _audioPublisher.publish(nextUnconsumedFrame, generation, _cache);

        _playbackController.startIfReady(readyLeadBlocks(), _audioPublisher.entireRemainderPublished());
    }

    void Scheduler::updateBackgroundAdmission()
    {
        if (_settings.policyType == SchedulingPolicyType::Fifo || !_playbackController.playRequested())
        {
            _backgroundGate.reset();
            return;
        }

        _backgroundGate.observe(readyLeadBlocks());
    }

    bool Scheduler::scheduleRenderJobs()
    {
        const int playheadFrame = _playbackProtocol.currentFrame();

        const int playheadChunk = playheadFrame < _totalFrames ? _layout.frameToChunk(playheadFrame) : _chunkCount;
        const int urgentEndChunk = urgentChunkEnd(playheadFrame);

        // Rebuild only when priorities may have materially changed.
        const bool classificationChanged = _pendingClassificationsDirty || playheadChunk != _lastClassifiedPlayheadChunk || urgentEndChunk != _lastClassifiedUrgentChunkEnd;

        // Refresh priority, deadline and distance for _pendingTiles. This is required for Priority scheduling, not for FIFO scheduling.
        if (_settings.policyType == SchedulingPolicyType::Priority && classificationChanged)
            refreshPendingClassifications(playheadFrame);

        _pendingClassificationsDirty = false;
        _lastClassifiedPlayheadChunk = playheadChunk;
        _lastClassifiedUrgentChunkEnd = urgentEndChunk;

        // (1) Playback-near chunks (urgent).
        if (_playbackController.playRequested() && playheadFrame < _totalFrames)
        {
            for (int chunk = playheadChunk; chunk < urgentEndChunk; ++chunk)
                scheduleChunk(chunk, playheadFrame);
        }

        // (2) Chunks intersecting the viewport. Urgent classification still takes precedence.
        if (_viewportLastFrame > _viewportFirstFrame)
        {
            const int firstChunk = _layout.frameToChunk(_viewportFirstFrame);

            const int lastVisibleFrame = std::min(_viewportLastFrame - 1, _totalFrames - 1);

            const int lastChunk = std::min(_layout.frameToChunk(lastVisibleFrame) + 1, _chunkCount);

            for (int chunk = firstChunk; chunk < lastChunk; ++chunk)
                scheduleChunk(chunk, playheadFrame);
        }

        // (3) Scan the timeline round-robin to fill non-urgent queue capacity.
        
        // Non-urgent work may be added only while the total pending size remains below this ceiling.
        const int nonUrgentLimitInTiles = pendingTileLimit(RenderPriority::Background);

        // The number of chunks to check for background work is limited to avoid spending too much time scanning the entire timeline.
        const int backgroundCheckLimitInChunks = std::min(_chunkCount, _settings.maxPendingTiles / _layout.tilesPerChunk());

        int checkedChunks = 0;

        // Loop while: 
        // 1. There is enough reserved non-urgent capacity for one complete chunk.
        // 2. The number of chunks checked does not exceed the configured limit.
        while (static_cast<int>(_pendingTiles.size()) + _layout.tilesPerChunk() <= nonUrgentLimitInTiles && checkedChunks < backgroundCheckLimitInChunks)
        {
            // scheduleChunk() already classifies the chunk. Capacity is available here, so false means the chunk needs no new job.
            if (scheduleChunk(_timelineScanCursorInChunks, playheadFrame))
                _timelineScanIdleChunks = 0;
            else
                _timelineScanIdleChunks = std::min(_timelineScanIdleChunks + 1, _chunkCount);

            _timelineScanCursorInChunks = (_timelineScanCursorInChunks + 1) % _chunkCount;

            ++checkedChunks;
        }

        // Stopping on capacity needs no extra pass: dispatch frees capacity and Executor progress wakes the Scheduler.
        // Stopping on budget does, until one full lap finds nothing to schedule.
        return checkedChunks == backgroundCheckLimitInChunks && _timelineScanIdleChunks < _chunkCount;
    }

    void Scheduler::refreshPendingClassifications(int playheadFrame)
    {
        _reclassificationBuffer.clear();

        const RenderJob* classifiedJob = nullptr;
        RenderClassification classification;

        while (!_pendingTiles.empty())
        {
            PendingRenderTile tile = _pendingTiles.top();
            _pendingTiles.pop();

            if (tile.job.get() != classifiedJob)
            {
                classifiedJob = tile.job.get();
                classification = classifyChunk(tile.job->chunk, playheadFrame);
            }

            tile.classification = classification;
            _reclassificationBuffer.push_back(std::move(tile));
        }

        for (PendingRenderTile& tile : _reclassificationBuffer)
            _pendingTiles.push(std::move(tile));
    }

    void Scheduler::makeRoomForUrgentChunk()
    {
        _reclassificationBuffer.clear();

        // Extract in priority order so reverse traversal visits the least important work first.
        while (!_pendingTiles.empty())
        {
            _reclassificationBuffer.push_back(_pendingTiles.top());
            _pendingTiles.pop();
        }

        int retainedTiles = static_cast<int>(std::count_if(_reclassificationBuffer.begin(), _reclassificationBuffer.end(),
        [](const PendingRenderTile& tile) { return !tile.job->isCancelled(); }));

        for (std::vector<PendingRenderTile>::reverse_iterator tile = _reclassificationBuffer.rbegin();
             tile != _reclassificationBuffer.rend() && retainedTiles + _layout.tilesPerChunk() > _settings.maxPendingTiles;
             ++tile
            )
        {
            if (tile->classification.priority == RenderPriority::Urgent || tile->job->isCancelled())
                continue;

            // Cancel the whole job: keeping only some of its pending tiles cannot produce a valid chunk.
            tile->job->cancel();
            _timelineScanIdleChunks = 0;
            for (const PendingRenderTile& candidate : _reclassificationBuffer)
            {
                if (candidate.job == tile->job)
                    --retainedTiles;
            }
        }

        for (PendingRenderTile& tile : _reclassificationBuffer)
        {
            if (tile.job->isCancelled())
            {
                // Retire only unsubmitted tiles. Workers still account for their accepted tiles.
                const int previousTilesRemaining = tile.job->tilesRemaining.fetch_sub(1, std::memory_order_acq_rel);
                assert(previousTilesRemaining > 0);
                if (previousTilesRemaining == 1)
                    _activeJobs.finish(tile.job);
            }
            else
                _pendingTiles.push(std::move(tile));
        }

        _reclassificationBuffer.clear();
    }

    RenderClassification Scheduler::classifyChunk(int chunk, int playheadFrame) const
    {
        if (chunk < 0 || chunk >= _chunkCount)
            throw std::out_of_range("chunk index is outside the timeline");

        const int boundedPlayhead = clampTimelineBoundary(playheadFrame, _totalFrames);
        const int chunkFirstFrame = _layout.firstFrameOfChunk(chunk);

        RenderClassification classification;
        classification.distanceInFrames = std::abs(chunkFirstFrame - boundedPlayhead);

        // Play intent drives urgent preparation before audio consumption is enabled.
        if (_playbackController.playRequested() && boundedPlayhead < _totalFrames)
        {
            const int firstUrgentChunk = _layout.frameToChunk(boundedPlayhead);
            const int lastUrgentChunk = urgentChunkEnd(boundedPlayhead);

            if (chunk >= firstUrgentChunk && chunk < lastUrgentChunk)
            {
                classification.priority = RenderPriority::Urgent;

                // The chunk containing the playhead is required immediately. Later chunks are required when playback reaches their start.
                classification.deadlineFrame = chunkFirstFrame;

                return classification;
            }
        }

        if (chunkIntersectsViewport(chunk))
        {
            classification.priority = RenderPriority::Visible;
            return classification;
        }

        classification.priority = RenderPriority::Background;
        return classification;
    }
    
    bool Scheduler::scheduleChunk(int chunk, int playheadFrame)
    {
        if (chunk < 0 || chunk >= _chunkCount)
            return false;

        if (cacheIsCurrent(chunk))
            return false;

        const int version = _versionTable.get(chunk);

        if (_activeJobs.hasCurrent(chunk, version))
            return false;

        const RenderClassification classification = classifyChunk(chunk, playheadFrame);
        const int queueLimit = pendingTileLimit(classification.priority);

        if (_settings.policyType == SchedulingPolicyType::Priority && classification.priority == RenderPriority::Urgent &&
            static_cast<int>(_pendingTiles.size()) + _layout.tilesPerChunk() > queueLimit)
            makeRoomForUrgentChunk();

        if (static_cast<int>(_pendingTiles.size()) + _layout.tilesPerChunk() > queueLimit)
            return false;

        const std::shared_ptr<RenderJob> jobToSchedule = _activeJobs.create(chunk, version);

        for (int tileIndex = 0; tileIndex < _layout.tilesPerChunk(); ++tileIndex)
        {
            PendingRenderTile tile;

            tile.job = jobToSchedule;
            tile.tileIndex = tileIndex;
            tile.classification = classification;
            tile.sequence = _nextTileSequence++;

            _pendingTiles.push(std::move(tile));
        }

        return true;
    }

    void Scheduler::dispatchPendingTiles()
    {
        while (!_pendingTiles.empty() && _executor.queuedTaskCount() < _executor.workerCount())
        {
            const PendingRenderTile& tile = _pendingTiles.top();

            if (!_backgroundGate.allowsBackground() && tile.classification.priority == RenderPriority::Background)
                return;
            
            RenderTask task;
            task.job = tile.job;
            task.tileIndex = tile.tileIndex;

            if (!_executor.submit(std::move(task)))
                return;

            _pendingTiles.pop();
        }
    }

    /* ------------------------------------------- Helpers ------------------------------------------------------------*/
    bool Scheduler::shutdownRequested() const
    {
        return _stopRequested.load(std::memory_order_acquire) || _sharedState.stop.load(std::memory_order_acquire);
    }

    void Scheduler::beginAudioGeneration(int targetFrame, bool suspendPlayback)
    {
        assert(targetFrame % _audioBlockFrames == 0 || targetFrame == _totalFrames);

        _playbackProtocol.beginGeneration(targetFrame, suspendPlayback);
        _audioPublisher.reset(targetFrame);
    }

    void Scheduler::invalidateVersions(int firstFrame, int lastFrame)
    {
        firstFrame = clampTimelineFrame(firstFrame, _totalFrames);
        lastFrame = clampTimelineFrame(std::max(firstFrame, lastFrame), _totalFrames);

        const int haloFirstFrame = std::max(0, firstFrame - _contextFrames);
        const int haloLastFrame = lastFrame + std::min(_contextFrames, _totalFrames - 1 - lastFrame);
        
        const int firstChunk = _layout.frameToChunk(haloFirstFrame);
        const int lastChunk = _layout.frameToChunk(haloLastFrame);

        for (int chunk = firstChunk; chunk <= lastChunk; ++chunk)
        {
            _versionTable.bump(chunk);
            _activeJobs.cancel(chunk);
        }

        // Invalidated chunks need new jobs: the timeline scan must revisit them.
        _timelineScanIdleChunks = 0;
    }

    bool Scheduler::cacheIsCurrent(int chunk) const
    {
        return _cache.findCurrent(chunk) != nullptr;
    }

    int Scheduler::readyLeadBlocks() const
    {
        return _audioPublisher.readyLeadBlocks(_playbackProtocol.currentFrame());
    }

    bool Scheduler::chunkIntersectsViewport(int chunk) const
    {
        if (_viewportFirstFrame >= _viewportLastFrame)
            return false;

        const int chunkFirstFrame = _layout.firstFrameOfChunk(chunk);
        const int chunkLastFrame = chunkFirstFrame + std::min(_layout.chunkFrames(), _totalFrames - chunkFirstFrame);

        // Both ranges are half-open:
        // chunk:    [chunkFirstFrame, chunkLastFrame)
        // viewport: [_viewportFirstFrame, _viewportLastFrame)
        return chunkFirstFrame < _viewportLastFrame && chunkLastFrame > _viewportFirstFrame;
    }

    int Scheduler::pendingTileLimit(RenderPriority priority) const
    {
        if (priority == RenderPriority::Urgent)
            return _settings.maxPendingTiles;

        return _settings.maxPendingTiles - _settings.urgentReservedTiles;
    }

    int Scheduler::urgentChunkEnd(int playheadFrame) const
    {
        assert(playheadFrame >= 0 && playheadFrame <= _totalFrames);
        if (playheadFrame == _totalFrames)
            return _chunkCount;

        const int firstChunk = _layout.frameToChunk(playheadFrame);
        const int configuredEnd = firstChunk + std::min(_settings.urgentChunks, _chunkCount - firstChunk);
        const int remainingBlocks = (_totalFrames - playheadFrame) / _audioBlockFrames;
        const int prebufferFrames = std::min(_settings.prebufferBlocks, remainingBlocks) * _audioBlockFrames;
        if (prebufferFrames == 0)
            return configuredEnd;

        // The exclusive end must include every chunk touched by the prebuffer range.
        const int prebufferEnd = _layout.frameToChunk(playheadFrame + prebufferFrames - 1) + 1;
        return std::max(configuredEnd, prebufferEnd);
    }

} // namespace anasa