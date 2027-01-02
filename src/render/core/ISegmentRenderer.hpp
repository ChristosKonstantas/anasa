#ifndef I_SEGMENT_RENDERER_HPP
#define I_SEGMENT_RENDERER_HPP

#include "render/core/SegmentRenderTypes.hpp"
#include <stop_token>

namespace anasa
{
    // Renders one whole segment (a phrase, a simulation window, ...) at one content version.
    // The implementation owns its content and decides what (segment, version) means.
    // Calls may allocate and block, so never use this on the audio thread. One caller at a time per instance.
    class ISegmentRenderer
    {
    public:
        virtual ~ISegmentRenderer() = default;

        ISegmentRenderer(const ISegmentRenderer&) = delete;
        ISegmentRenderer& operator=(const ISegmentRenderer&) = delete;
        ISegmentRenderer(ISegmentRenderer&&) = delete;
        ISegmentRenderer& operator=(ISegmentRenderer&&) = delete;

        virtual SegmentRenderFormat format() const noexcept = 0;

        // Success returns PCM matching format(). Cancellation throws SegmentRenderCancelled.
        // Other failures keep their own error. Cancellation is cooperative, with no guaranteed interruption time.
        virtual SegmentRenderResult render(int segment, int version, std::stop_token stopToken = {}) = 0;

    protected:
        ISegmentRenderer() = default;
    };
} // namespace anasa

#endif // I_SEGMENT_RENDERER_HPP