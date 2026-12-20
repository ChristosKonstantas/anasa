#ifndef ANASA_APP_INFERENCE_BENCHMARK_HPP
#define ANASA_APP_INFERENCE_BENCHMARK_HPP

#include "audio/AudioBuffer.hpp"
#include "render/models/singing-voice/PhraseRenderTypes.hpp"
#include <chrono>
#include <string_view>

// Standalone TIGER v106 inference benchmark. Offline tool; never call from an audio callback.
class InferenceBenchmark
{
public:
    int run(int argc, char** argv);

private:
    using Clock = std::chrono::steady_clock;

    struct AudioStatistics
    {
        double checksum = 0.0; // Sum of squared samples across both channels.
        double rms = 0.0;
        double peak = 0.0;
        std::size_t clippedSamples = 0;
    };

    static double elapsedMs(Clock::time_point start);
    static int argument(std::string_view text, int minimum, int maximum);
    static anasa::SingingRequest makeExample(int transpose, anasa::PhraseRenderFormat format);
    static double stageMs(const anasa::PhraseRenderResult& result, std::string_view name);
    static AudioStatistics checkAudio(const anasa::PhraseRenderResult& rendered, anasa::PhraseRenderFormat format, int expectedFrames);

    // Exercise the existing interfaces using completed PCM. No inference occurs here.
    static anasa::AudioBuffer deliverTiles(const anasa::AudioBuffer& source);
};

#endif // ANASA_APP_INFERENCE_BENCHMARK_HPP