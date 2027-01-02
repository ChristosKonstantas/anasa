#include "render/core/SegmentTileRenderer.hpp"
#include <cmath>
#include <stdexcept>
#include <utility>

namespace anasa
{
    SegmentTileRenderer::SegmentTileRenderer(std::unique_ptr<ISegmentRenderer> renderer, const IChunkVersionReader& versions)
        : _renderer(requireRenderer(std::move(renderer))),
          _format(_renderer->format()),
          _versions(versions),
          _cancellation(versions)
    {
        if (_format.sampleRate <= 0 || _format.channelCount <= 0 || _format.segmentFrames <= 0 || _format.segmentCount <= 0)
            throw std::invalid_argument("Segment renderer format must be positive");

        if (_versions.count() != _format.segmentCount)
            throw std::invalid_argument("Segment renderer and version table do not match");
    }

    std::unique_ptr<ISegmentRenderer> SegmentTileRenderer::requireRenderer(std::unique_ptr<ISegmentRenderer> renderer)
    {
        if (!renderer)
            throw std::invalid_argument("Segment renderer must not be null");
        return renderer;
    }

    bool SegmentTileRenderer::renderTile(RenderJob& job, int tileIndex, const std::atomic<bool>& stopRequested) const
    {
        std::lock_guard<std::mutex> lock(_mutex);

        validateJob(job, tileIndex);

        if (_cancellation.shouldCancel(job, stopRequested))
        {
            job.cancel();
            return false;
        }

        ++_metrics.renderCalls;
        const Clock::time_point start = Clock::now();

        try
        {
            const SegmentRenderResult result = _renderer->render(job.chunk, job.version, job.cancellationToken());

            if (_cancellation.shouldCancel(job, stopRequested))
                return cancel(job, start);

            copyResult(result, job);

            if (_cancellation.shouldCancel(job, stopRequested))
                return cancel(job, start);

            ++_metrics.completedSegments;
            recordElapsed(start);
            return true;
        }
        catch (const SegmentRenderCancelled&)
        {
            return cancel(job, start);
        }
        catch (...)
        {
            ++_metrics.failedSegments;
            recordElapsed(start);
            throw;
        }
    }

    SegmentRenderMetrics SegmentTileRenderer::metrics() const
    {
        std::lock_guard<std::mutex> lock(_mutex);
        return _metrics;
    }

    void SegmentTileRenderer::validateJob(const RenderJob& job, int tileIndex) const
    {
        if (tileIndex != 0 || job.layout.tilesPerChunk() != 1 || job.layout.chunkFrames() != _format.segmentFrames || job.samples.frameCount() != _format.segmentFrames || job.samples.channelCount() != _format.channelCount || job.chunk < 0 || job.chunk >= _format.segmentCount)
            throw std::invalid_argument("Segment rendering requires one correctly sized tile per job");
    }

    void SegmentTileRenderer::copyResult(const SegmentRenderResult& result, RenderJob& job) const
    {
        if (result.samples.channelCount() != job.samples.channelCount() || result.samples.frameCount() != job.samples.frameCount())
            throw std::runtime_error("Segment renderer returned an unexpected audio format");

        for (int channel = 0; channel < job.samples.channelCount(); ++channel)
        {
            for (int frame = 0; frame < job.samples.frameCount(); ++frame)
            {
                const float sample = result.samples[channel][frame];

                if (!std::isfinite(sample))
                    throw std::runtime_error("Segment renderer returned non-finite audio");

                job.samples[channel][frame] = sample;
            }
        }
    }

    bool SegmentTileRenderer::cancel(RenderJob& job, Clock::time_point start) const
    {
        job.cancel();
        ++_metrics.cancelledSegments;
        recordElapsed(start);
        return false;
    }

    void SegmentTileRenderer::recordElapsed(Clock::time_point start) const
    {
        _metrics.renderMilliseconds += std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    }
} // namespace anasa