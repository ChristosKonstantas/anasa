#ifndef SEGMENT_TILE_RENDERER_HPP
#define SEGMENT_TILE_RENDERER_HPP

#include "render/core/IChunkVersionReader.hpp"
#include "render/core/ISegmentRenderer.hpp"
#include "render/core/ITileRenderer.hpp"
#include "render/core/RenderCancellation.hpp"
#include <chrono>
#include <memory>
#include <mutex>

namespace anasa
{
    struct SegmentRenderMetrics
    {
        long long renderCalls = 0;
        long long completedSegments = 0;
        long long cancelledSegments = 0;
        long long failedSegments = 0;
        double renderMilliseconds = 0.0;
    };

    // Adapts any ISegmentRenderer to the executor: one whole segment per job, one tile per chunk.
    // Chunk index is the segment index. The scheduler owns the PCM cache.
    class SegmentTileRenderer final : public ITileRenderer
    {
    public:
        SegmentTileRenderer(std::unique_ptr<ISegmentRenderer> renderer, const IChunkVersionReader& versions);

        bool renderTile(RenderJob& job, int tileIndex, const std::atomic<bool>& stopRequested) const override;

        SegmentRenderMetrics metrics() const;

    private:
        using Clock = std::chrono::steady_clock;

        static std::unique_ptr<ISegmentRenderer> requireRenderer(std::unique_ptr<ISegmentRenderer> renderer);

        void validateJob(const RenderJob& job, int tileIndex) const;
        void copyResult(const SegmentRenderResult& result, RenderJob& job) const;
        bool cancel(RenderJob& job, Clock::time_point start) const;
        void recordElapsed(Clock::time_point start) const;

        std::unique_ptr<ISegmentRenderer> _renderer;
        SegmentRenderFormat               _format;
        const IChunkVersionReader&        _versions;
        RenderCancellation                _cancellation;

        // ISegmentRenderer allows one caller at a time, and executor workers may call concurrently.
        mutable std::mutex                _mutex;
        mutable SegmentRenderMetrics      _metrics;
    };
} // namespace anasa

#endif // SEGMENT_TILE_RENDERER_HPP