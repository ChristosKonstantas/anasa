#ifndef INFERENCE_BACKEND_FACTORY_HPP
#define INFERENCE_BACKEND_FACTORY_HPP

#include <memory>

#include "inference/IInferenceBackend.hpp"
#include "inference/InferenceTarget.hpp"

namespace anasa
{
    // CPU target for the machine running this build.
    InferenceTarget hostCpuTarget(int threads) noexcept;

    // True when this build can create a backend for target.
    bool isInferenceTargetSupported(const InferenceTarget& target) noexcept;

    // Unsupported targets throw std::invalid_argument.
    std::unique_ptr<IInferenceBackend> createInferenceBackend(const InferenceTarget& target);

} // namespace anasa

#endif // INFERENCE_BACKEND_FACTORY_HPP