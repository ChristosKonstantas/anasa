#ifndef I_INFERENCE_SESSION_HPP
#define I_INFERENCE_SESSION_HPP

#include "inference/InferenceTensor.hpp"
#include <stop_token>
#include <string>
#include <vector>

namespace anasa
{
    // One loaded model. Calls may allocate and block, so never use this on the audio thread.
    // One caller at a time per instance.
    class IInferenceSession
    {
    public:
        virtual ~IInferenceSession() = default;

        IInferenceSession(const IInferenceSession&) = delete;
        IInferenceSession& operator=(const IInferenceSession&) = delete;
        IInferenceSession(IInferenceSession&&) = delete;
        IInferenceSession& operator=(IInferenceSession&&) = delete;

        // Returns one output per requested name, in the same order.
        // Cancellation throws InferenceCancelled. Other failures throw their own error.
        virtual std::vector<TensorOutput> run(const std::vector<TensorInput>& inputs, const std::vector<std::string>& outputNames, std::stop_token stopToken = {}) = 0;

    protected:
        IInferenceSession() = default;
    };

} // namespace anasa

#endif // I_INFERENCE_SESSION_HPP