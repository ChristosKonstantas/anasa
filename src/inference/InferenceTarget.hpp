#ifndef INFERENCE_TARGET_HPP
#define INFERENCE_TARGET_HPP

#include "inference/InferenceTypes.hpp"

namespace anasa
{
    // Where and how a model runs. Backends reject targets they do not support.
    struct InferenceTarget
    {
        InferenceRuntime   runtime = InferenceRuntime::OnnxRuntime;
        ExecutionProvider  provider = ExecutionProvider::Cpu;
        TargetArchitecture architecture = TargetArchitecture::X86_64;

        /* Intra-op threads used by CPU execution */
        int threads = 4;
    };

} // namespace anasa

#endif // INFERENCE_TARGET_HPP