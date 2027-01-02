#include "TestSegmentRenderer.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace anasa
{
    TestSegmentRenderer::TestSegmentRenderer(SegmentRenderFormat format, VersionTable& versions, TestSegmentBehaviour behaviour)
        : _format(format),
          _versionTable(versions),
          _behaviour(behaviour)
    {}

    SegmentRenderFormat TestSegmentRenderer::format() const noexcept
    {
        return _format;
    }

    SegmentRenderResult TestSegmentRenderer::render(int segment, int version, std::stop_token)
    {
        segments.push_back(segment);
        versions.push_back(version);

        if (_behaviour == TestSegmentBehaviour::Cancel)
            throw SegmentRenderCancelled();

        if (_behaviour == TestSegmentBehaviour::Fail)
            throw std::runtime_error("test segment failure");

        if (_behaviour == TestSegmentBehaviour::EditDuring)
            _versionTable.bump(segment);

        const int frames = _behaviour == TestSegmentBehaviour::WrongSize ? _format.segmentFrames - 1 : _format.segmentFrames;
        const float value = _behaviour == TestSegmentBehaviour::NonFinite ? std::numeric_limits<float>::quiet_NaN() : expectedSample(segment, version);

        SegmentRenderResult result;
        result.samples = AudioBuffer(_format.channelCount, frames);

        for (int channel = 0; channel < _format.channelCount; ++channel)
            std::fill(result.samples[channel].begin(), result.samples[channel].end(), value);

        result.stages = {{"test", 0.0}};
        return result;
    }

    float TestSegmentRenderer::expectedSample(int segment, int version) noexcept
    {
        return static_cast<float>(segment) + 0.1f * static_cast<float>(version);
    }
} // namespace anasa