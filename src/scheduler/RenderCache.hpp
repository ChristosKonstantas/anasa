#ifndef RENDER_CACHE_HPP
#define RENDER_CACHE_HPP

#include <vector>

#include "render/core/RenderLayout.hpp"
#include "render/core/IChunkVersionReader.hpp"
#include "render/core/RenderTypes.hpp"
#include "scheduler/IRenderCacheReader.hpp"

namespace anasa
{
    // Scheduler-thread only, or its owner while stopped. versions must outlive the cache.
    class RenderCache final : public IRenderCacheReader
    {
    public:
        RenderCache(int channelCount, int totalFrames, const IChunkVersionReader& versions, RenderLayout layout = RenderLayout());

        int chunkCount() const noexcept override;
        const AudioBuffer* findCurrent(int chunk) const override;

        bool store(int chunk, int version, const AudioBuffer& samples);

    private:
        const RenderLayout         _layout;
        const int                  _channelCount;
        const IChunkVersionReader& _versions;
        std::vector<CacheEntry>    _cacheEntries;
    };
} // namespace anasa

#endif // RENDER_CACHE_HPP