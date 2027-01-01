#include "inference/InferenceCancelled.hpp"

namespace anasa
{
    InferenceCancelled::InferenceCancelled()
        : std::runtime_error("Inference cancelled")
    {}

} // namespace anasa