#include <stdexcept>

#include <catch2/catch_test_macros.hpp>

#include "inference/InferenceBackendFactory.hpp"

namespace anasa
{
    TEST_CASE("InferenceBackendFactory: rejects targets without a backend")
    {
        InferenceTarget gpu;
        gpu.provider = ExecutionProvider::Cuda;

        InferenceTarget arm;
        arm.architecture = TargetArchitecture::Aarch64;

        REQUIRE_FALSE(isInferenceTargetSupported(gpu));
        REQUIRE_THROWS_AS(createInferenceBackend(gpu), std::invalid_argument);

        if (hostArchitecture() != TargetArchitecture::Aarch64)
        {
            REQUIRE_FALSE(isInferenceTargetSupported(arm));
            REQUIRE_THROWS_AS(createInferenceBackend(arm), std::invalid_argument);
        }
    }

#ifdef ANASA_ONNXRUNTIME
    TEST_CASE("InferenceBackendFactory: creates the ONNX Runtime CPU backend")
    {
        InferenceTarget target;
        target.architecture = hostArchitecture();
        target.threads = 2;

        REQUIRE(isInferenceTargetSupported(target));

        const std::unique_ptr<IInferenceBackend> backend = createInferenceBackend(target);

        REQUIRE(backend != nullptr);
        REQUIRE(backend->target().provider == ExecutionProvider::Cpu);
        REQUIRE(backend->target().threads == 2);
        REQUIRE_THROWS(backend->createSession("missing-model.onnx"));
    }

    TEST_CASE("InferenceBackendFactory: rejects invalid thread counts")
    {
        InferenceTarget target;
        target.architecture = hostArchitecture();
        target.threads = 0;

        REQUIRE_THROWS_AS(createInferenceBackend(target), std::invalid_argument);
    }
#endif
}