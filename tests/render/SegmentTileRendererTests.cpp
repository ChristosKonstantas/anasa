#include <atomic>
#include <memory>
#include <stdexcept>

#include <catch2/catch_test_macros.hpp>

#include "TestSegmentRenderer.hpp"
#include "functions/Functions.hpp"
#include "render/core/SegmentTileRenderer.hpp"
#include "render/core/VersionTable.hpp"

namespace anasa
{
    static constexpr SegmentRenderFormat TEST_SEGMENT_FORMAT{48000, 2, 256, 4};

    static RenderLayout testSegmentLayout()
    {
        return RenderLayout(TEST_SEGMENT_FORMAT.segmentFrames, TEST_SEGMENT_FORMAT.segmentFrames);
    }

    TEST_CASE("SegmentTileRenderer: renders one whole segment into the job")
    {
        VersionTable versions(TEST_SEGMENT_FORMAT.segmentCount);
        versions.bump(2);

        auto fake = std::make_unique<TestSegmentRenderer>(TEST_SEGMENT_FORMAT, versions, TestSegmentBehaviour::Render);
        TestSegmentRenderer& segments = *fake;
        SegmentTileRenderer renderer(std::move(fake), versions);

        RenderJob job(TEST_SEGMENT_FORMAT.channelCount, testSegmentLayout());
        functions::initializeJob(job, versions, 2);
        std::atomic<bool> stopRequested{false};

        REQUIRE(renderer.renderTile(job, 0, stopRequested));
        REQUIRE(segments.segments == std::vector<int>{2});
        REQUIRE(segments.versions == std::vector<int>{job.version});
        REQUIRE(job.samples[0][0] == TestSegmentRenderer::expectedSample(2, job.version));
        REQUIRE(job.samples[1][TEST_SEGMENT_FORMAT.segmentFrames - 1] == TestSegmentRenderer::expectedSample(2, job.version));

        const SegmentRenderMetrics metrics = renderer.metrics();
        REQUIRE(metrics.renderCalls == 1);
        REQUIRE(metrics.completedSegments == 1);
        REQUIRE(metrics.cancelledSegments == 0);
        REQUIRE(metrics.failedSegments == 0);
    }

    TEST_CASE("SegmentTileRenderer: cancels without rendering when the job is already stale")
    {
        VersionTable versions(TEST_SEGMENT_FORMAT.segmentCount);
        auto fake = std::make_unique<TestSegmentRenderer>(TEST_SEGMENT_FORMAT, versions, TestSegmentBehaviour::Render);
        TestSegmentRenderer& segments = *fake;
        SegmentTileRenderer renderer(std::move(fake), versions);

        RenderJob job(TEST_SEGMENT_FORMAT.channelCount, testSegmentLayout());
        functions::initializeJob(job, versions, 1);
        versions.bump(1);
        std::atomic<bool> stopRequested{false};

        REQUIRE_FALSE(renderer.renderTile(job, 0, stopRequested));
        REQUIRE(job.isCancelled());
        REQUIRE(segments.segments.empty());
        REQUIRE(renderer.metrics().renderCalls == 0);
    }

    TEST_CASE("SegmentTileRenderer: cancellation from the renderer or an edit during rendering cancels the job")
    {
        TestSegmentBehaviour behaviour = TestSegmentBehaviour::Cancel;

        SECTION("renderer throws SegmentRenderCancelled") { behaviour = TestSegmentBehaviour::Cancel; }
        SECTION("content is edited while rendering") { behaviour = TestSegmentBehaviour::EditDuring; }

        VersionTable versions(TEST_SEGMENT_FORMAT.segmentCount);
        SegmentTileRenderer renderer(std::make_unique<TestSegmentRenderer>(TEST_SEGMENT_FORMAT, versions, behaviour), versions);

        RenderJob job(TEST_SEGMENT_FORMAT.channelCount, testSegmentLayout());
        functions::initializeJob(job, versions, 0);
        std::atomic<bool> stopRequested{false};

        REQUIRE_FALSE(renderer.renderTile(job, 0, stopRequested));
        REQUIRE(job.isCancelled());
        REQUIRE(renderer.metrics().cancelledSegments == 1);
        REQUIRE(renderer.metrics().completedSegments == 0);
    }

    TEST_CASE("SegmentTileRenderer: bad renderer output throws and counts as failed")
    {
        TestSegmentBehaviour behaviour = TestSegmentBehaviour::Fail;

        SECTION("renderer error") { behaviour = TestSegmentBehaviour::Fail; }
        SECTION("non-finite samples") { behaviour = TestSegmentBehaviour::NonFinite; }
        SECTION("wrong frame count") { behaviour = TestSegmentBehaviour::WrongSize; }

        VersionTable versions(TEST_SEGMENT_FORMAT.segmentCount);
        SegmentTileRenderer renderer(std::make_unique<TestSegmentRenderer>(TEST_SEGMENT_FORMAT, versions, behaviour), versions);

        RenderJob job(TEST_SEGMENT_FORMAT.channelCount, testSegmentLayout());
        functions::initializeJob(job, versions, 3);
        std::atomic<bool> stopRequested{false};

        REQUIRE_THROWS_AS(renderer.renderTile(job, 0, stopRequested), std::runtime_error);
        REQUIRE(renderer.metrics().failedSegments == 1);
    }

    TEST_CASE("SegmentTileRenderer: rejects mismatched setup and job layout")
    {
        VersionTable versions(TEST_SEGMENT_FORMAT.segmentCount);
        VersionTable tooFew(TEST_SEGMENT_FORMAT.segmentCount - 1);

        REQUIRE_THROWS_AS(SegmentTileRenderer(nullptr, versions), std::invalid_argument);
        REQUIRE_THROWS_AS(SegmentTileRenderer(std::make_unique<TestSegmentRenderer>(TEST_SEGMENT_FORMAT, versions, TestSegmentBehaviour::Render), tooFew), std::invalid_argument);

        SegmentTileRenderer renderer(std::make_unique<TestSegmentRenderer>(TEST_SEGMENT_FORMAT, versions, TestSegmentBehaviour::Render), versions);
        std::atomic<bool> stopRequested{false};

        RenderJob tiled(TEST_SEGMENT_FORMAT.channelCount, RenderLayout(TEST_SEGMENT_FORMAT.segmentFrames, TEST_SEGMENT_FORMAT.segmentFrames / 2));
        functions::initializeJob(tiled, versions, 0);
        REQUIRE_THROWS_AS(renderer.renderTile(tiled, 0, stopRequested), std::invalid_argument);

        RenderJob outOfRange(TEST_SEGMENT_FORMAT.channelCount, testSegmentLayout());
        outOfRange.chunk = TEST_SEGMENT_FORMAT.segmentCount;
        REQUIRE_THROWS_AS(renderer.renderTile(outOfRange, 0, stopRequested), std::invalid_argument);
    }
} // namespace anasa