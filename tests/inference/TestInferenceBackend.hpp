#ifndef TEST_INFERENCE_BACKEND_HPP
#define TEST_INFERENCE_BACKEND_HPP

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "inference/IInferenceBackend.hpp"

namespace anasa
{
    // What the test backend saw. Shared so tests can read it after the backend moved into a renderer.
    struct TestInferenceLog
    {
        std::vector<std::filesystem::path>    models;
        std::vector<std::vector<std::string>> runInputs;
    };

    // Answers "mel" with zeros shaped {1, frames, 128} and "waveform" with 0.25 shaped {1, frames * 512}.
    // frames comes from the "f0" input. A requested stop throws InferenceCancelled.
    class TestInferenceSession final : public IInferenceSession
    {
    public:
        explicit TestInferenceSession(std::shared_ptr<TestInferenceLog> log);

        std::vector<TensorOutput> run(const std::vector<TensorInput>& inputs, const std::vector<std::string>& outputNames, std::stop_token stopToken = {}) override;

    private:
        static std::int64_t frameCount(const std::vector<TensorInput>& inputs);

        std::shared_ptr<TestInferenceLog> _log;
    };

    // Creates TestInferenceSession for any model path without opening the file.
    class TestInferenceBackend final : public IInferenceBackend
    {
    public:
        explicit TestInferenceBackend(std::shared_ptr<TestInferenceLog> log);

        InferenceTarget target() const noexcept override;
        std::string runtimeVersion() const override;
        std::unique_ptr<IInferenceSession> createSession(const std::filesystem::path& model) override;

    private:
        std::shared_ptr<TestInferenceLog> _log;
    };
} // namespace anasa

#endif // TEST_INFERENCE_BACKEND_HPP