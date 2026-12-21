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
        REQUIRE_FALSE(isInferenceTargetSupported(arm));
        REQUIRE_THROWS_AS(createInferenceBackend(gpu), std::invalid_argument);
        REQUIRE_THROWS_AS(createInferenceBackend(arm), std::invalid_argument);
    }
}