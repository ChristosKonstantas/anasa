#include "render/core/RenderTypes.hpp"

namespace anasa
{
    RenderJob::RenderJob(int channelCount, RenderLayout renderLayout)
        : layout(renderLayout),
          tilesRemaining(layout.tilesPerChunk()),
          samples(channelCount, layout.chunkFrames())
    {}

    bool RenderJob::isCancelled() const noexcept
    {
        return _cancellation.stop_requested();
    }

    void RenderJob::cancel() noexcept
    {
        _cancellation.request_stop();
    }

    std::stop_token RenderJob::cancellationToken() const noexcept
    {
        return _cancellation.get_token();
    }

    CacheEntry::CacheEntry(int channelCount, int chunkFrames)
        : samples(channelCount, chunkFrames)
    {}
} // namespace anasa