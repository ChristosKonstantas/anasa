#include <stdexcept>
#include <string>

#include "inference/InferenceBackendFactory.hpp"

#ifdef ANASA_ONNXRUNTIME
#include "inference/onnx/OnnxBackend.hpp"
#endif

namespace anasa
{
    InferenceTarget hostCpuTarget(int threads) noexcept
    {
        InferenceTarget target;
        target.runtime = InferenceRuntime::OnnxRuntime;
        target.provider = ExecutionProvider::Cpu;
        target.architecture = hostArchitecture();
        target.threads = threads;
        return target;
    }

    bool isInferenceTargetSupported(const InferenceTarget& target) noexcept
    {
#ifdef ANASA_ONNXRUNTIME
        if (OnnxBackend::supports(target))
            return true;
#endif

        (void)target;
        return false;
    }

    std::unique_ptr<IInferenceBackend> createInferenceBackend(const InferenceTarget& target)
    {
#ifdef ANASA_ONNXRUNTIME
        if (OnnxBackend::supports(target))
            return std::make_unique<OnnxBackend>(target);
#endif

        throw std::invalid_argument(std::string("Unsupported inference target: ") + toString(target.runtime) + " / " + toString(target.provider) + " / " + toString(target.architecture));
    }

} // namespace anasa