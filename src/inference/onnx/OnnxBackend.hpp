#ifndef ONNX_BACKEND_HPP
#define ONNX_BACKEND_HPP

#include <onnxruntime_cxx_api.h>

#include "inference/IInferenceBackend.hpp"
namespace anasa
{
    // ONNX Runtime backend. Supports ExecutionProvider::Cpu on X86_64 and Aarch64.
    // Sessions keep references to this backend's environment and options.
    class OnnxBackend final : public IInferenceBackend
    {
    public:
        explicit OnnxBackend(const InferenceTarget& target);

        static bool supports(const InferenceTarget& target) noexcept;

        InferenceTarget target() const noexcept override;
        std::string runtimeVersion() const override;
        std::unique_ptr<IInferenceSession> createSession(const std::filesystem::path& model) override;

    private:
        static const InferenceTarget& requireSupported(const InferenceTarget& target);
        static Ort::Env makeEnvironment();
        static Ort::SessionOptions makeOptions(const InferenceTarget& target);

        InferenceTarget     _target;
        Ort::Env            _environment;
        Ort::SessionOptions _options;
    };

} // namespace anasa

#endif // ONNX_BACKEND_HPP