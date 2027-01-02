#ifndef TEST_SEGMENT_RENDERER_HPP
#define TEST_SEGMENT_RENDERER_HPP

#include <vector>

#include "render/core/ISegmentRenderer.hpp"
#include "render/core/VersionTable.hpp"

namespace anasa
{
    enum class TestSegmentBehaviour
    {
        Render,      // Fills every sample with segment + 0.1 * version.
        Cancel,      // Throws SegmentRenderCancelled.
        Fail,        // Throws std::runtime_error.
        NonFinite,   // Returns NaN samples.
        WrongSize,   // Returns one frame too few.
        EditDuring   // Bumps the segment's version, then renders normally.
    };

    // Deterministic ISegmentRenderer for SegmentTileRenderer tests. Records every (segment, version) call.
    class TestSegmentRenderer final : public ISegmentRenderer
    {
    public:
        TestSegmentRenderer(SegmentRenderFormat format, VersionTable& versions, TestSegmentBehaviour behaviour);

        SegmentRenderFormat format() const noexcept override;
        SegmentRenderResult render(int segment, int version, std::stop_token stopToken = {}) override;

        static float expectedSample(int segment, int version) noexcept;

        std::vector<int> segments;
        std::vector<int> versions;

    private:
        SegmentRenderFormat  _format;
        VersionTable&        _versionTable;
        TestSegmentBehaviour _behaviour;
    };
} // namespace anasa

#endif // TEST_SEGMENT_RENDERER_HPP