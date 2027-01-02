#ifndef SEGMENT_RENDER_TYPES_HPP
#define SEGMENT_RENDER_TYPES_HPP

#include "audio/AudioBuffer.hpp"
#include <stdexcept>
#include <string>
#include <vector>

namespace anasa
{
    // Fixed output of one segment renderer. Every segment has the same length.
    struct SegmentRenderFormat
    {
        int sampleRate = 0;
        int channelCount = 0;
        int segmentFrames = 0; // Audio frames in one segment.
        int segmentCount = 0;
    };

    // How long one named stage of a render took, for example "acoustic" or "vocoder".
    struct RenderStageTiming
    {
        std::string name;
        double milliseconds = 0.0;
    };

    // Owned PCM for one segment, shaped channelCount x segmentFrames.
    struct SegmentRenderResult
    {
        AudioBuffer samples;
        std::vector<RenderStageTiming> stages;
    };

    class SegmentRenderCancelled final : public std::runtime_error
    {
    public:
        SegmentRenderCancelled() : std::runtime_error("Segment rendering cancelled"){};
    };
} // namespace anasa

#endif // SEGMENT_RENDER_TYPES_HPP