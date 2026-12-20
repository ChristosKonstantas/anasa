#include "render/core/PcmRenderKernel.hpp"

#include <stdexcept>
#include <utility>

namespace anasa
{
    PcmRenderKernel::PcmRenderKernel(AudioBuffer samples, int version)
        : _samples(std::move(samples)), _version(version)
    {
        if (_samples.channelCount() <= 0 || _samples.frameCount() <= 0)
            throw std::invalid_argument("PCM must not be empty");
    }

    float PcmRenderKernel::renderSample(int channel, int globalFrame, int version) const
    {
        if (version != _version)
            throw std::runtime_error("PCM is unavailable for this content version");
        if (channel < 0 || channel >= _samples.channelCount() || globalFrame < 0)
            throw std::out_of_range("Invalid PCM sample position");
        return globalFrame < _samples.frameCount() ? _samples[channel][globalFrame] : 0.0f;
    }
} // namespace anasa