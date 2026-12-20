#ifndef OPEN_VPI_RENDERER_HPP
#define OPEN_VPI_RENDERER_HPP

#include "render/models/singing-voice/IPhraseRenderer.hpp"
#include <onnxruntime_cxx_api.h>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace anasa
{
    // TIGER v106/fresh CPU adapter. One caller at a time; never call on the audio thread.
    // Renders whole phrases. This is not an ITileRenderer implementation.
    class OpenVpiRenderer final : public IPhraseRenderer
    {
    public:
        static constexpr int SAMPLE_RATE = 44100;
        static constexpr int HOP_SIZE = 512;
        static constexpr int CHANNELS = 2;
        static constexpr int MAX_MEL_FRAMES = 4096;

        OpenVpiRenderer(const std::filesystem::path& voicebank, int threads, int steps);

        PhraseRenderFormat format() const noexcept override;
        PhraseRenderResult render(const SingingRequest& request, std::stop_token stopToken = {}) override;

    private:
        using Clock = std::chrono::steady_clock;

        static double milliseconds(Clock::time_point start, Clock::time_point end);
        static std::int64_t checkedSteps(int steps);
        static Ort::Env makeEnvironment();
        static Ort::SessionOptions makeOptions(int threads);
        static std::array<float, 256> readSpeaker(const std::filesystem::path& path);
        static std::unordered_map<std::string, std::int64_t> readPhonemes(const std::filesystem::path& path);

        template<class T, std::size_t Rank>
        static Ort::Value tensor(const Ort::MemoryInfo& memory, T* data, std::size_t count, const std::array<std::int64_t, Rank>& shape);

        static void checkShape(const Ort::Value& value, const std::vector<std::int64_t>& expected);
        static void throwIfStopped(std::stop_token token);

        // A stop callback must not throw. If ORT cannot terminate the run, the checks
        // around Run still discard its output once execution returns.
        static void requestTermination(Ort::RunOptions& options) noexcept;

        std::int64_t _steps;
        Ort::Env _environment;
        Ort::SessionOptions _options;
        Ort::Session _acoustic;
        Ort::Session _vocoder;
        std::array<float, 256> _speaker;
        std::unordered_map<std::string, std::int64_t> _phonemes;
    };
}

#endif // OPEN_VPI_RENDERER_HPP