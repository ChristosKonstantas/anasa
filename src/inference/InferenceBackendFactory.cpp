#include "inference/InferenceBackendFactory.hpp"

#include <stdexcept>
#include <string>

namespace anasa
{
    // In progress //
    bool isInferenceTargetSupported(const InferenceTarget& target) noexcept
    {
        (void)target;
        return false;
    }

    std::unique_ptr<IInferenceBackend> createInferenceBackend(const InferenceTarget& target)
    {
        if (!isInferenceTargetSupported(target))
            throw std::invalid_argument(std::string("Unsupported inference target: ") + toString(target.runtime) + " / " + toString(target.provider) + " / " + toString(target.architecture));

        throw std::logic_error("Supported inference target without a backend");
    }

} // namespace anasa