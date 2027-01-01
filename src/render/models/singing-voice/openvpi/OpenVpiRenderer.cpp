#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <utility>

#include "render/models/singing-voice/openvpi/OpenVpiRenderer.hpp"
#include "inference/InferenceCancelled.hpp"
#include "inference/InferenceTensor.hpp"

namespace anasa
{
    double OpenVpiRenderer::milliseconds(Clock::time_point start, Clock::time_point end)
    {
        return std::chrono::duration<double, std::milli>(end - start).count();
    }

    std::int64_t OpenVpiRenderer::checkedSteps(int steps)
    {
        if (steps < 1 || steps > 100)
            throw std::invalid_argument("steps must be in [1, 100]");
        return steps;
    }

    std::array<float, 256> OpenVpiRenderer::readSpeaker(const std::filesystem::path& path)
    {
        static_assert(std::endian::native == std::endian::little && sizeof(float) == 4);
        std::array<float, 256> speaker{};
        std::ifstream file(path, std::ios::binary);
        if (!file || std::filesystem::file_size(path) != sizeof(speaker))
            throw std::runtime_error("Expected a 256-float speaker embedding: " + path.string());
        if (!file.read(reinterpret_cast<char*>(speaker.data()), sizeof(speaker)))
            throw std::runtime_error("Could not read speaker embedding");
        for (float value : speaker)
            if (!std::isfinite(value))
                throw std::runtime_error("Non-finite speaker embedding");
        return speaker;
    }

    std::unordered_map<std::string, std::int64_t> OpenVpiRenderer::readPhonemes(const std::filesystem::path& path)
    {
        std::ifstream file(path);
        if (!file)
            throw std::runtime_error("Could not open phoneme table: " + path.string());
        std::unordered_map<std::string, std::int64_t> ids;
        std::string phone;
        std::int64_t index = 0;
        while (file >> phone)
            if (!ids.emplace(phone, index++).second)
                throw std::runtime_error("Duplicate phoneme: " + phone);
        if (file.bad() || ids.empty())
            throw std::runtime_error("Invalid phoneme table");
        return ids;
    }

    void OpenVpiRenderer::throwIfStopped(std::stop_token token)
    {
        if (token.stop_requested())
            throw PhraseRenderCancelled();
    }
    
    std::unique_ptr<IInferenceBackend> OpenVpiRenderer::requireBackend(std::unique_ptr<IInferenceBackend> backend)
    {
        if (!backend)
            throw std::invalid_argument("OpenVpiRenderer requires an inference backend");
        return backend;
    }

    void OpenVpiRenderer::checkShape(const std::vector<TensorOutput>& outputs, const std::vector<std::int64_t>& expected)
    {
        if (outputs.size() != 1 || outputs[0].shape != expected || outputs[0].values.size() != tensorElementCount(expected))
            throw std::runtime_error("Unexpected model output shape");
    }

    OpenVpiRenderer::OpenVpiRenderer(const std::filesystem::path& voicebank, std::unique_ptr<IInferenceBackend> backend, int steps)
        : _steps(checkedSteps(steps)),
          _backend(requireBackend(std::move(backend))),
          _acoustic(_backend->createSession(voicebank / "dsacoustic/acoustic.onnx")),
          _vocoder(_backend->createSession(voicebank / "dsvocoder/tgm_hifigan.onnx")),
          _speaker(readSpeaker(voicebank / "dsacoustic/tiger_fresh.emb")),
          _phonemes(readPhonemes(voicebank / "dsacoustic/phonemes.txt"))
    {}

    PhraseRenderFormat OpenVpiRenderer::format() const noexcept
    {
        return {SAMPLE_RATE, CHANNELS, HOP_SIZE};
    }

    PhraseRenderResult OpenVpiRenderer::render(const SingingRequest& request, std::stop_token stopToken)
    {
        throwIfStopped(stopToken);

        if (request.sampleRate != SAMPLE_RATE || request.hopSize != HOP_SIZE)
            throw std::invalid_argument("Request conditioning grid does not match the renderer");

        if (request.phonemes.empty() || request.phonemes.size() != request.durations.size())
            throw std::invalid_argument("Provide one duration per phoneme");

        if (request.f0.empty() || request.f0.size() > MAX_MEL_FRAMES)
            throw std::invalid_argument("Phrase must contain 1..4096 mel frames");

        const std::int64_t frames = static_cast<std::int64_t>(request.f0.size());

        std::int64_t total = 0;
        for (std::int64_t duration : request.durations)
        {
            if (duration <= 0 || duration > frames - total)
                throw std::invalid_argument("Invalid phoneme duration");

            total += duration;
        }

        if (total != frames)
            throw std::invalid_argument("Durations must sum to the f0 frame count");

        for (float frequency : request.f0)
            if (!std::isfinite(frequency) || frequency < 0.0f)
                throw std::invalid_argument("f0 must contain finite non-negative frequencies");

        std::vector<std::int64_t> tokens;
        tokens.reserve(request.phonemes.size());

        for (const auto& phone : request.phonemes)
        {
            const auto found = _phonemes.find(phone);
            if (found == _phonemes.end())
                throw std::invalid_argument("Unknown phoneme: " + phone);

            tokens.push_back(found->second);
        }

                // Input views point into these buffers; keep them alive through both runs.
        const std::vector<std::int64_t>& durations = request.durations;
        const std::vector<float>& f0 = request.f0;
        const std::vector<float> gender(f0.size(), 0.0f);
        const std::vector<float> velocity(f0.size(), 1.0f);
        std::vector<float> speaker(f0.size() * _speaker.size());

        for (std::size_t frame = 0; frame < f0.size(); ++frame)
            std::copy(_speaker.begin(), _speaker.end(), speaker.data() + frame * _speaker.size());

        const float depth = 0.6f;
        const std::int64_t steps = _steps;
        const std::int64_t phones = static_cast<std::int64_t>(tokens.size());

        const std::vector<TensorInput> acousticInputs
        {
            makeTensorInput("tokens", tokens.data(), tokens.size(), {1, phones}),
            makeTensorInput("durations", durations.data(), durations.size(), {1, phones}),
            makeTensorInput("f0", f0.data(), f0.size(), {1, frames}),
            makeTensorInput("gender", gender.data(), gender.size(), {1, frames}),
            makeTensorInput("velocity", velocity.data(), velocity.size(), {1, frames}),
            makeTensorInput("spk_embed", speaker.data(), speaker.size(), {1, frames, 256}),
            makeTensorInput("depth", &depth, 1, {}),
            makeTensorInput("steps", &steps, 1, {})
        };

        try
        {
            const Clock::time_point acousticStart = Clock::now();
            const std::vector<TensorOutput> acoustic = _acoustic->run(acousticInputs, {"mel"}, stopToken);
            const Clock::time_point acousticEnd = Clock::now();

            checkShape(acoustic, {1, frames, 128});
            const TensorOutput& mel = acoustic[0];

            const std::vector<TensorInput> vocoderInputs
            {
                makeTensorInput("mel", mel.values.data(), mel.values.size(), mel.shape),
                makeTensorInput("f0", f0.data(), f0.size(), {1, frames})
            };

            throwIfStopped(stopToken);

            const Clock::time_point vocoderStart = Clock::now();
            const std::vector<TensorOutput> vocoder = _vocoder->run(vocoderInputs, {"waveform"}, stopToken);
            const Clock::time_point vocoderEnd = Clock::now();

            checkShape(vocoder, {1, frames * HOP_SIZE});
            const TensorOutput& waveform = vocoder[0];

            PhraseRenderResult result;
            result.samples = AudioBuffer(CHANNELS, static_cast<int>(frames * HOP_SIZE));
            result.sampleRate = SAMPLE_RATE;

            const float* mono = waveform.values.data();

            for (int frame = 0; frame < result.samples.frameCount(); ++frame)
            {
                if (!std::isfinite(mono[frame]))
                    throw std::runtime_error("Non-finite model output");

                result.samples[0][frame] = mono[frame];
                result.samples[1][frame] = mono[frame];
            }

            result.stages =
            {
                {"acoustic", milliseconds(acousticStart, acousticEnd)},
                {"vocoder", milliseconds(vocoderStart, vocoderEnd)}
            };

            throwIfStopped(stopToken);
            return result;
        }
        catch (const InferenceCancelled&)
        {
            throw PhraseRenderCancelled();
        }
    }
} // namespace anasa