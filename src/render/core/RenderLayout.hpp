#ifndef RENDER_LAYOUT_HPP
#define RENDER_LAYOUT_HPP

#include "render/core/RenderConstants.hpp"

namespace anasa
{
    class RenderLayout
    {
    public:
        RenderLayout() = default;

        RenderLayout(int chunkFrames, int tileFrames);

        int chunkFrames() const noexcept;
        int tileFrames() const noexcept;
        int tilesPerChunk() const noexcept;

        int chunkCount(int totalFrames) const;

        int frameToChunk(int frame) const noexcept;

        int firstFrameOfChunk(int chunk) const;

    private:
        int _chunkFrames = CHUNK_FRAMES;
        int _tileFrames = TILE_FRAMES;
    };
}

#endif // RENDER_LAYOUT_HPP