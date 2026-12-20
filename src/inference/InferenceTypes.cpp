#include "inference/InferenceTypes.hpp"

#include <stdexcept>
#include <string>

namespace anasa
{
    const char* toString(InferenceRuntime runtime) noexcept
    {
        switch (runtime)
        {
            case InferenceRuntime::OnnxRuntime: return "onnxruntime";
        }

        return "unknown";
    }

    const char* toString(ExecutionProvider provider) noexcept
    {
        switch (provider)
        {
            case ExecutionProvider::Cpu:      return "cpu";
            case ExecutionProvider::Cuda:     return "cuda";
            case ExecutionProvider::DirectMl: return "directml";
            case ExecutionProvider::TensorRt: return "tensorrt";
        }

        return "unknown";
    }

    const char* toString(TargetArchitecture architecture) noexcept
    {
        switch (architecture)
        {
            case TargetArchitecture::X86_64:  return "x86_64";
            case TargetArchitecture::Aarch64: return "aarch64";
        }

        return "unknown";
    }

    InferenceRuntime parseInferenceRuntime(std::string_view name)
    {
        if (name == "onnxruntime")
            return InferenceRuntime::OnnxRuntime;

        throw std::invalid_argument("Unknown inference runtime: " + std::string(name));
    }

    ExecutionProvider parseExecutionProvider(std::string_view name)
    {
        if (name == "cpu")
            return ExecutionProvider::Cpu;

        if (name == "cuda")
            return ExecutionProvider::Cuda;

        if (name == "directml")
            return ExecutionProvider::DirectMl;

        if (name == "tensorrt")
            return ExecutionProvider::TensorRt;

        throw std::invalid_argument("Unknown execution provider: " + std::string(name));
    }

    TargetArchitecture parseTargetArchitecture(std::string_view name)
    {
        if (name == "x86_64")
            return TargetArchitecture::X86_64;

        if (name == "aarch64")
            return TargetArchitecture::Aarch64;

        throw std::invalid_argument("Unknown target architecture: " + std::string(name));
    }

    TargetArchitecture hostArchitecture() noexcept
    {
#if defined(__aarch64__) || defined(_M_ARM64)
        return TargetArchitecture::Aarch64;
#else
        return TargetArchitecture::X86_64;
#endif
    }

} // namespace anasa
