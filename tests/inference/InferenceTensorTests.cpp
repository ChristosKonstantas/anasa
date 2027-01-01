#include <array>
#include <cstdint>
#include <stdexcept>

#include <catch2/catch_test_macros.hpp>

#include "inference/InferenceTensor.hpp"

namespace anasa
{
    TEST_CASE("InferenceTensor: counts elements from the shape")
    {
        REQUIRE(tensorElementCount({}) == 1);
        REQUIRE(tensorElementCount({1, 172}) == 172);
        REQUIRE(tensorElementCount({1, 172, 128}) == 22016);
        REQUIRE(tensorElementCount({1, 0}) == 0);
        REQUIRE_THROWS_AS(tensorElementCount({1, -1}), std::invalid_argument);
    }

    TEST_CASE("InferenceTensor: builds typed input views")
    {
        const std::array<float, 6> values{};
        const std::array<std::int64_t, 2> tokens{3, 4};

        const TensorInput frames = makeTensorInput("f0", values.data(), values.size(), {1, 6});
        const TensorInput phonemes = makeTensorInput("tokens", tokens.data(), tokens.size(), {1, 2});

        REQUIRE(frames.name == "f0");
        REQUIRE(frames.type == TensorElementType::Float32);
        REQUIRE(frames.data == values.data());
        REQUIRE(frames.elementCount == 6);
        REQUIRE(phonemes.type == TensorElementType::Int64);
        REQUIRE(phonemes.shape == std::vector<std::int64_t>{1, 2});
    }

    TEST_CASE("InferenceTensor: rejects data that does not match the shape")
    {
        const std::array<float, 6> values{};
        const float* missing = nullptr;

        REQUIRE_THROWS_AS(makeTensorInput("f0", values.data(), values.size(), {1, 5}), std::invalid_argument);
        REQUIRE_THROWS_AS(makeTensorInput("f0", missing, 1, {}), std::invalid_argument);
    }
}