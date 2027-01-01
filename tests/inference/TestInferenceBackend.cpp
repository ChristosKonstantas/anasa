#include "TestInferenceBackend.hpp"

#include <stdexcept>
#include <utility>

#include "inference/InferenceCancelled.hpp"

namespace anasa
{
    TestInferenceSession::TestInferenceSession(std::shared_ptr<TestInferenceLog> log)
        : _log(std::move(log))
    {}

    std::vector<TensorOutput> TestInferenceSession::run(const std::vector<TensorInput>& inputs, const std::vector<std::string>& outputNames, std::stop_token stopToken)
    {
        if (stopToken.stop_requested())
            throw InferenceCancelled();

        std::vector<std::string> names;
        for (const TensorInput& input : inputs)
            names.push_back(input.name);
        _log->runInputs.push_back(names);

        const std::int64_t frames = frameCount(inputs);

        TensorOutput output;
        output.name = outputNames.at(0);

        if (output.name == "mel")
        {
            output.shape = {1, frames, 128};
            output.values.assign(tensorElementCount(output.shape), 0.0f);
        }
        else if (output.name == "waveform")
        {
            output.shape = {1, frames * 512};
            output.values.assign(tensorElementCount(output.shape), 0.25f);
        }
        else
            throw std::invalid_argument("Unknown test output: " + output.name);

        return {output};
    }

    std::int64_t TestInferenceSession::frameCount(const std::vector<TensorInput>& inputs)
    {
        for (const TensorInput& input : inputs)
            if (input.name == "f0" && input.shape.size() == 2)
                return input.shape[1];

        throw std::invalid_argument("Test session needs an f0 input shaped {1, frames}");
    }

    TestInferenceBackend::TestInferenceBackend(std::shared_ptr<TestInferenceLog> log)
        : _log(std::move(log))
    {}

    InferenceTarget TestInferenceBackend::target() const noexcept
    {
        return {};
    }

    std::string TestInferenceBackend::runtimeVersion() const
    {
        return "test";
    }

    std::unique_ptr<IInferenceSession> TestInferenceBackend::createSession(const std::filesystem::path& model)
    {
        _log->models.push_back(model);
        return std::make_unique<TestInferenceSession>(_log);
    }

} // namespace anasa