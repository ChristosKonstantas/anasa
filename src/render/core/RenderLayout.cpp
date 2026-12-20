#include "render/core/RenderLayout.hpp"

#include <cassert>
#include <limits>
#include <stdexcept>

namespace anasa
{
    RenderLayout::RenderLayout(int chunkFrames, int tileFrames)
        : _chunkFrames(chunkFrames), _tileFrames(tileFrames)
    {
        if (_chunkFrames <= 0 || _tileFrames <= 0 || _chunkFrames % _tileFrames != 0)
            throw std::invalid_argument("Render chunks must contain a positive integral number of tiles");
    }

    int RenderLayout::chunkFrames() const noexcept
    {
        return _chunkFrames;
    }

    int RenderLayout::tileFrames() const noexcept
    {
        return _tileFrames;
    }

    int RenderLayout::tilesPerChunk() const noexcept
    {
        return _chunkFrames / _tileFrames;
    }

    int RenderLayout::chunkCount(int totalFrames) const
    {
        if (totalFrames <= 0)
            throw std::invalid_argument("Timeline must contain frames");

        return 1 + (totalFrames - 1) / _chunkFrames;
    }

    int RenderLayout::frameToChunk(int frame) const noexcept
    {
        assert(frame >= 0);
        return frame / _chunkFrames;
    }

    int RenderLayout::firstFrameOfChunk(int chunk) const
    {
        if (chunk < 0 || chunk > std::numeric_limits<int>::max() / _chunkFrames)
            throw std::out_of_range("Chunk position exceeds the supported frame range");

        return chunk * _chunkFrames;
    }
} // namespace anasa