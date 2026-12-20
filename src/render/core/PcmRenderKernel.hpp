#ifndef PCM_RENDER_KERNEL_HPP
#define PCM_RENDER_KERNEL_HPP

#include "audio/AudioBuffer.hpp"
#include "render/core/IRenderKernel.hpp"

namespace anasa
{
    // Immutable PCM for one content revision, starting at timeline frame zero.
    // Caller must use the PCM's sample rate. This class does not resample or infer.
    class PcmRenderKernel final : public IRenderKernel
    {
    public:
        PcmRenderKernel(AudioBuffer samples, int version);

        float renderSample(int channel, int globalFrame, int version) const override;

    private:
        const AudioBuffer _samples;
        const int _version;
    };
}

#endif // PCM_RENDER_KERNEL_HPP