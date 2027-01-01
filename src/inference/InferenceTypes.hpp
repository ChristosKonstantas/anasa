#ifndef INFERENCE_TYPES_HPP
#define INFERENCE_TYPES_HPP

#include <string_view>

namespace anasa
{
    /* Library that loads and runs the model graph */
    enum class InferenceRuntime
    {
        OnnxRuntime
    };

    /* Hardware backend used by the runtime. TensorRt here is the ONNX Runtime execution provider, not standalone TensorRT */
    enum class ExecutionProvider
    {
        Cpu,
        Cuda,
        DirectMl,
        TensorRt
    };

    /* Instruction set of the machine that runs inference */
    enum class TargetArchitecture
    {
        X86_64,
        Aarch64
    };

    const char* toString(InferenceRuntime runtime) noexcept;
    const char* toString(ExecutionProvider provider) noexcept;
    const char* toString(TargetArchitecture architecture) noexcept;

    // Parses the names returned by toString(). Unknown names throw std::invalid_argument.
    InferenceRuntime   parseInferenceRuntime(std::string_view name);
    ExecutionProvider  parseExecutionProvider(std::string_view name);
    TargetArchitecture parseTargetArchitecture(std::string_view name);

    // Architecture this binary was compiled for.
    TargetArchitecture hostArchitecture() noexcept;

} // namespace anasa

#endif // INFERENCE_TYPES_HPP
