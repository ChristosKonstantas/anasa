#include "inference/InferenceTensor.hpp"

#include <limits>
#include <stdexcept>
#include <utility>

namespace anasa
{
    std::size_t tensorElementCount(const std::vector<std::int64_t>& shape)
    {
        std::size_t count = 1;

        for (std::int64_t dimension : shape)
        {
            if (dimension < 0)
                throw std::invalid_argument("Tensor dimensions must not be negative");

            if (dimension != 0 && count > std::numeric_limits<std::size_t>::max() / static_cast<std::size_t>(dimension))
                throw std::length_error("Tensor element count overflows");

            count *= static_cast<std::size_t>(dimension);
        }

        return count;
    }

    TensorInput makeTensorInput(std::string name, const float* data, std::size_t count, std::vector<std::int64_t> shape)
    {
        if (data == nullptr || count != tensorElementCount(shape))
            throw std::invalid_argument("Tensor data does not match its shape: " + name);

        return {std::move(name), TensorElementType::Float32, std::move(shape), data, count};
    }

    TensorInput makeTensorInput(std::string name, const std::int64_t* data, std::size_t count, std::vector<std::int64_t> shape)
    {
        if (data == nullptr || count != tensorElementCount(shape))
            throw std::invalid_argument("Tensor data does not match its shape: " + name);

        return {std::move(name), TensorElementType::Int64, std::move(shape), data, count};
    }

} // namespace anasa