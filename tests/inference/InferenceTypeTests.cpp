#include <array>
#include <stdexcept>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "inference/InferenceTarget.hpp"
#include "inference/InferenceTypes.hpp"

namespace anasa
{
    TEST_CASE("InferenceTypes: names round-trip through parse")
    {
        REQUIRE(parseInferenceRuntime(toString(InferenceRuntime::OnnxRuntime)) == InferenceRuntime::OnnxRuntime);

        const std::array<ExecutionProvider, 4> providers{ExecutionProvider::Cpu, ExecutionProvider::Cuda, ExecutionProvider::DirectMl, ExecutionProvider::TensorRt};

        for (ExecutionProvider provider : providers)
            REQUIRE(parseExecutionProvider(toString(provider)) == provider);

        const std::array<TargetArchitecture, 2> architectures{TargetArchitecture::X86_64, TargetArchitecture::Aarch64};

        for (TargetArchitecture architecture : architectures)
            REQUIRE(parseTargetArchitecture(toString(architecture)) == architecture);
    }

    TEST_CASE("InferenceTypes: uses lowercase command-line names")
    {
        REQUIRE(std::string_view(toString(InferenceRuntime::OnnxRuntime)) == "onnxruntime");
        REQUIRE(std::string_view(toString(ExecutionProvider::Cpu)) == "cpu");
        REQUIRE(std::string_view(toString(ExecutionProvider::Cuda)) == "cuda");
        REQUIRE(std::string_view(toString(ExecutionProvider::DirectMl)) == "directml");
        REQUIRE(std::string_view(toString(ExecutionProvider::TensorRt)) == "tensorrt");
        REQUIRE(std::string_view(toString(TargetArchitecture::X86_64)) == "x86_64");
        REQUIRE(std::string_view(toString(TargetArchitecture::Aarch64)) == "aarch64");
    }

    TEST_CASE("InferenceTypes: rejects unknown names")
    {
        REQUIRE_THROWS_AS(parseInferenceRuntime("onnx"), std::invalid_argument);
        REQUIRE_THROWS_AS(parseExecutionProvider("CPU"), std::invalid_argument);
        REQUIRE_THROWS_AS(parseExecutionProvider(""), std::invalid_argument);
        REQUIRE_THROWS_AS(parseTargetArchitecture("arm"), std::invalid_argument);
    }

    TEST_CASE("InferenceTarget: defaults to ONNX Runtime on the CPU")
    {
        const InferenceTarget target;

        REQUIRE(target.runtime == InferenceRuntime::OnnxRuntime);
        REQUIRE(target.provider == ExecutionProvider::Cpu);
        REQUIRE(target.architecture == TargetArchitecture::X86_64);
        REQUIRE(target.threads == 4);
    }

    TEST_CASE("InferenceTypes: reports the compiled architecture")
    {
#if defined(__aarch64__) || defined(_M_ARM64)
        REQUIRE(hostArchitecture() == TargetArchitecture::Aarch64);
#else
        REQUIRE(hostArchitecture() == TargetArchitecture::X86_64);
#endif
    }
}
