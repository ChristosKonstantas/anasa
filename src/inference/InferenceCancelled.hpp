#ifndef INFERENCE_CANCELLED_HPP
#define INFERENCE_CANCELLED_HPP

#include <stdexcept>

namespace anasa
{
    // Thrown by IInferenceSession::run() when its stop token was triggered.
    class InferenceCancelled final : public std::runtime_error
    {
    public:
        InferenceCancelled();
    };

} // namespace anasa

#endif // INFERENCE_CANCELLED_HPP