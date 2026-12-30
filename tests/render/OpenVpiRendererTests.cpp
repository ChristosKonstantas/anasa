#include <array>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "../inference/TestInferenceBackend.hpp"
#include "render/models/singing-voice/openvpi/OpenVpiRenderer.hpp"

namespace anasa
{
    // Writes the voicebank files OpenVpiRenderer reads itself. The .onnx files are never opened by the test backend.
    static std::filesystem::path makeTestVoicebank()
    {
        const std::filesystem::path root = std::filesystem::temp_directory_path() / "anasa-openvpi-renderer-tests";
        std::filesystem::create_directories(root / "dsacoustic");

        const std::array<float, 256> speaker{};
        std::ofstream embedding(root / "dsacoustic/tiger_fresh.emb", std::ios::binary);
        embedding.write(reinterpret_cast<const char*>(speaker.data()), sizeof(speaker));

        std::ofstream phonemes(root / "dsacoustic/phonemes.txt");
        phonemes << "SP\nla\n";

        return root;
    }

    static SingingRequest makeTestRequest()
    {
        SingingRequest request;
        request.sampleRate = OpenVpiRenderer::SAMPLE_RATE;
        request.hopSize = OpenVpiRenderer::HOP_SIZE;
        request.phonemes = {"la", "SP"};
        request.durations = {3, 2};
        request.f0 = {220.0f, 220.0f, 220.0f, 0.0f, 0.0f};
        return request;
    }

    TEST_CASE("OpenVpiRenderer: runs the acoustic model and the vocoder through the inference backend")
    {
        const std::filesystem::path voicebank = makeTestVoicebank();
        const std::shared_ptr<TestInferenceLog> log = std::make_shared<TestInferenceLog>();

        OpenVpiRenderer renderer(voicebank, std::make_unique<TestInferenceBackend>(log), 4);
        const PhraseRenderResult result = renderer.render(makeTestRequest());

        REQUIRE(log->models == std::vector<std::filesystem::path>{voicebank / "dsacoustic/acoustic.onnx", voicebank / "dsvocoder/tgm_hifigan.onnx"});
        REQUIRE(log->runInputs.size() == 2);
        REQUIRE(log->runInputs[0] == std::vector<std::string>{"tokens", "durations", "f0", "gender", "velocity", "spk_embed", "depth", "steps"});
        REQUIRE(log->runInputs[1] == std::vector<std::string>{"mel", "f0"});

        REQUIRE(result.sampleRate == OpenVpiRenderer::SAMPLE_RATE);
        REQUIRE(result.samples.channelCount() == OpenVpiRenderer::CHANNELS);
        REQUIRE(result.samples.frameCount() == 5 * OpenVpiRenderer::HOP_SIZE);
        REQUIRE(result.samples[0][0] == 0.25f);
        REQUIRE(result.samples[1][result.samples.frameCount() - 1] == 0.25f);
        REQUIRE(result.stages.size() == 2);
    }

    TEST_CASE("OpenVpiRenderer: maps inference cancellation to PhraseRenderCancelled")
    {
        const std::shared_ptr<TestInferenceLog> log = std::make_shared<TestInferenceLog>();
        OpenVpiRenderer renderer(makeTestVoicebank(), std::make_unique<TestInferenceBackend>(log), 4);

        std::stop_source stop;
        stop.request_stop();

        REQUIRE_THROWS_AS(renderer.render(makeTestRequest(), stop.get_token()), PhraseRenderCancelled);
    }

    TEST_CASE("OpenVpiRenderer: rejects a missing backend and unknown phonemes")
    {
        const std::filesystem::path voicebank = makeTestVoicebank();
        REQUIRE_THROWS_AS(OpenVpiRenderer(voicebank, nullptr, 4), std::invalid_argument);

        OpenVpiRenderer renderer(voicebank, std::make_unique<TestInferenceBackend>(std::make_shared<TestInferenceLog>()), 4);
        SingingRequest request = makeTestRequest();
        request.phonemes[1] = "xx";

        REQUIRE_THROWS_AS(renderer.render(request), std::invalid_argument);
    }
} // namespace anasa