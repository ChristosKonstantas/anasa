#include "inference/onnx/OnnxBackend.hpp"
#include "inference/onnx/OnnxSession.hpp"

#include <stdexcept>
#include <string>

namespace anasa
{
    OnnxBackend::OnnxBackend(const InferenceTarget& target)
        : _target(requireSupported(target)),
          _environment(makeEnvironment()),
          _options(makeOptions(_target))
    {}

    bool OnnxBackend::supports(const InferenceTarget& target) noexcept
    {
        return target.runtime == InferenceRuntime::OnnxRuntime && target.provider == ExecutionProvider::Cpu && target.architecture == hostArchitecture();
    }

    InferenceTarget OnnxBackend::target() const noexcept
    {
        return _target;
    }

    std::string OnnxBackend::runtimeVersion() const
    {
        return Ort::GetVersionString();
    }

    std::unique_ptr<IInferenceSession> OnnxBackend::createSession(const std::filesystem::path& model)
    {
        return std::make_unique<OnnxSession>(_environment, _options, model);
    }

    const InferenceTarget& OnnxBackend::requireSupported(const InferenceTarget& target)
    {
        if (!supports(target))
            throw std::invalid_argument(std::string("ONNX Runtime backend does not support: ") + toString(target.provider) + " / " + toString(target.architecture));

        if (target.threads < 1 || target.threads > 64)
            throw std::invalid_argument("threads must be in [1, 64]");

        return target;
    }

    Ort::Env OnnxBackend::makeEnvironment()
    {
        // An older onnxruntime library found first on the search path cannot serve this API version.
        if (OrtGetApiBase()->GetApi(ORT_API_VERSION) == nullptr)
            throw std::runtime_error(std::string("ONNX Runtime library is older than the headers. Loaded version: ") + OrtGetApiBase()->GetVersionString());

        Ort::Env environment(ORT_LOGGING_LEVEL_WARNING, "anasa");
        environment.DisableTelemetryEvents();
        return environment;
    }

    Ort::SessionOptions OnnxBackend::makeOptions(const InferenceTarget& target)
    {
        Ort::SessionOptions options;
        options.SetIntraOpNumThreads(target.threads);
        options.SetInterOpNumThreads(1);
        options.SetExecutionMode(ExecutionMode::ORT_SEQUENTIAL);
        options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
        options.AddConfigEntry("session.intra_op.allow_spinning", "0");
        return options;
    }

} // namespace anasa