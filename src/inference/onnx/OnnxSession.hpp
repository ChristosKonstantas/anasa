#ifndef ONNX_SESSION_HPP
#define ONNX_SESSION_HPP

#include <onnxruntime_cxx_api.h>
#include <filesystem>

#include "inference/IInferenceSession.hpp"
namespace anasa
{
    // One ONNX model loaded through ONNX Runtime. One caller at a time; never call on the audio thread.
    class OnnxSession final : public IInferenceSession
    {
    public:
        OnnxSession(const Ort::Env& environment, const Ort::SessionOptions& options, const std::filesystem::path& model);

        std::vector<TensorOutput> run(const std::vector<TensorInput>& inputs, const std::vector<std::string>& outputNames, std::stop_token stopToken = {}) override;

    private:
        static Ort::Value makeValue(const Ort::MemoryInfo& memory, const TensorInput& input);
        static TensorOutput copyOutput(const std::string& name, const Ort::Value& value);
        static void throwIfStopped(std::stop_token stopToken);

        // A stop callback must not throw. If ORT cannot terminate the run, the checks
        // around Run still discard its output once execution returns.
        static void requestTermination(Ort::RunOptions& options) noexcept;

        Ort::Session    _session;
        Ort::MemoryInfo _memory;
    };

} // namespace anasa

#endif // ONNX_SESSION_HPP