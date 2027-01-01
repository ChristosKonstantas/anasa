#ifndef INFERENCE_TENSOR_HPP
#define INFERENCE_TENSOR_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace anasa
{
    enum class TensorElementType
    {
        Float32,
        Int64
    };

    // Non-owning view of one model input. The caller keeps data alive until run() returns.
    struct TensorInput
    {
        std::string               name;
        TensorElementType         type = TensorElementType::Float32;
        std::vector<std::int64_t> shape;
        const void*               data = nullptr;
        std::size_t               elementCount = 0;
    };

    // Owned copy of one float model output.
    struct TensorOutput
    {
        std::string               name;
        std::vector<std::int64_t> shape;
        std::vector<float>        values;
    };

    // Number of elements described by shape. An empty shape is a scalar. Negative dimensions throw.
    std::size_t tensorElementCount(const std::vector<std::int64_t>& shape);

    // Build input views. count must equal tensorElementCount(shape).
    TensorInput makeTensorInput(std::string name, const float* data, std::size_t count, std::vector<std::int64_t> shape);
    TensorInput makeTensorInput(std::string name, const std::int64_t* data, std::size_t count, std::vector<std::int64_t> shape);

} // namespace anasa

#endif // INFERENCE_TENSOR_HPP