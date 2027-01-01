#ifndef I_INFERENCE_BACKEND_HPP
#define I_INFERENCE_BACKEND_HPP

#include <filesystem>
#include <memory>
#include <string>

#include "inference/IInferenceSession.hpp"
#include "inference/InferenceTarget.hpp"

namespace anasa
{
    // Creates sessions for one InferenceTarget. Sessions may outlive the call but not the backend.
    class IInferenceBackend
    {
    public:
        virtual ~IInferenceBackend() = default;

        IInferenceBackend(const IInferenceBackend&) = delete;
        IInferenceBackend& operator=(const IInferenceBackend&) = delete;
        IInferenceBackend(IInferenceBackend&&) = delete;
        IInferenceBackend& operator=(IInferenceBackend&&) = delete;

        virtual InferenceTarget target() const noexcept = 0;
        // Version of the loaded runtime library, for logs and benchmarks.
        virtual std::string runtimeVersion() const = 0;

        // Loads a model file. Failures throw.
        virtual std::unique_ptr<IInferenceSession> createSession(const std::filesystem::path& model) = 0;

    protected:
        IInferenceBackend() = default;
    };

} // namespace anasa

#endif // I_INFERENCE_BACKEND_HPP