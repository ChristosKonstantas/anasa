#ifndef OPEN_VPI_RENDERER_HPP
#define OPEN_VPI_RENDERER_HPP

#include "inference/IInferenceBackend.hpp"
#include "inference/IInferenceSession.hpp"
#include "render/models/singing-voice/IPhraseRenderer.hpp"
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace anasa
{
    // TIGER v106/fresh adapter. Runs the acoustic model and the vocoder through an IInferenceBackend.
    // One caller at a time; never call on the audio thread. Renders whole phrases. This is not an ITileRenderer implementation.
    class OpenVpiRenderer final : public IPhraseRenderer
    {
    public:
        static constexpr int SAMPLE_RATE = 44100;
        static constexpr int HOP_SIZE = 512;
        static constexpr int CHANNELS = 2;
        static constexpr int MAX_MEL_FRAMES = 4096;

        // Takes ownership of backend. Both model sessions are created from it and released before it.
        OpenVpiRenderer(const std::filesystem::path& voicebank, std::unique_ptr<IInferenceBackend> backend, int steps);

        PhraseRenderFormat format() const noexcept override;
        PhraseRenderResult render(const SingingRequest& request, std::stop_token stopToken = {}) override;

    private:
        using Clock = std::chrono::steady_clock;

        static double                                        milliseconds(Clock::time_point start, Clock::time_point end);
        static std::int64_t                                  checkedSteps(int steps);
        static std::unique_ptr<IInferenceBackend>            requireBackend(std::unique_ptr<IInferenceBackend> backend);
        static std::array<float, 256>                        readSpeaker(const std::filesystem::path& path);
        static std::unordered_map<std::string, std::int64_t> readPhonemes(const std::filesystem::path& path);
        static void                                          checkShape(const std::vector<TensorOutput>& outputs, const std::vector<std::int64_t>& expected);
        static void                                          throwIfStopped(std::stop_token token);

        std::int64_t                                  _steps;
        std::unique_ptr<IInferenceBackend>            _backend;
        std::unique_ptr<IInferenceSession>            _acoustic;
        std::unique_ptr<IInferenceSession>            _vocoder;
        std::array<float, 256>                        _speaker;
        std::unordered_map<std::string, std::int64_t> _phonemes;
    };
}

#endif // OPEN_VPI_RENDERER_HPP