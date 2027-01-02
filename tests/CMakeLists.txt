# Build tests only if BUILD_TESTS is enabled
if(BUILD_TESTS)
    # Here you should add any new test .cpp files
    set(TEST_SOURCES
        functions/Functions.hpp
        benchmarks/Benchmark.hpp
        
        # Utils tests
        utils/queues/SpscQueueTests.cpp
        utils/queues/TestQueuePayload.cpp

        # Render tests
        render/TestVersionReader.cpp
        render/TestRenderKernel.cpp
        render/RenderTests.cpp
        render/SyntheticRenderKernelTests.cpp
        render/RenderCancellationTests.cpp
        render/TestSegmentRenderer.cpp
        render/SegmentTileRendererTests.cpp

        # Inference tests
        inference/InferenceTypesTests.cpp
        inference/InferenceTensorTests.cpp
        inference/InferenceBackendFactoryTests.cpp
        inference/TestInferenceBackend.cpp

        # Execution tests
        execution/TestTileRenderer.cpp
        execution/ImmediateRenderExecutor.cpp
        execution/ControlledRenderExecutor.cpp
        execution/RenderTaskProcessorTests.cpp
        execution/ExecutorContractTests.cpp
        execution/ExecutorTests.cpp

        # Audio tests
        audio/AudioSimulatorTests.cpp
        audio/AudioBlockProcessorTests.cpp
        audio/AudioBufferTests.cpp

        # Playback tests
        playback/PlaybackProtocolTests.cpp
        playback/PlaybackControllerTests.cpp
        playback/BackgroundRenderGateTests.cpp

        # Scheduler tests
        scheduler/SchedulingPolicyTests.cpp
        scheduler/SchedulerTestRig.hpp
        scheduler/SchedulerPrebufferTestRig.hpp
        scheduler/SchedulerAdmissionTestRig.hpp
        scheduler/SchedulerIntegrationTests.cpp
        scheduler/SchedulerBoundaryTests.cpp
        scheduler/SchedulerPrebufferTests.cpp
        scheduler/SchedulerAdmissionTests.cpp
        scheduler/TimelineAudioPublisherTests.cpp
        scheduler/RenderCacheTests.cpp
        scheduler/ActiveRenderJobsTests.cpp

        # Engine tests
        engine/EngineTests.cpp
    )

    add_executable(tests ${TEST_SOURCES})
    
    add_subdirectory(functions)

    if(BENCHMARKS)
        target_compile_definitions(tests PRIVATE enable_benchmarks)
        add_subdirectory(benchmarks)
        target_link_libraries(tests PRIVATE benchmarks)
    endif()
    
    # Here you should add any new declared interface
    target_link_libraries(tests
                           PRIVATE 
                          Catch2::Catch2WithMain
                          funcs
                          queues
                          audio-buffer
                          audio-processing 
                          audio-simulator
                          playback
                          renderer
                          synthetic-model
                          inference-contracts
                          inference
                          executor
                          scheduler
                          engine
    )

    source_group(
        TREE "${CMAKE_CURRENT_SOURCE_DIR}"
        PREFIX "tests"
        FILES ${TEST_SOURCES}
    )
    
    if(OPENVPI)
        target_sources(tests PRIVATE render/OpenVpiRendererTests.cpp)
        target_link_libraries(tests PRIVATE openvpi-renderer)
        anasa_copy_onnxruntime_dlls(tests)
    endif()

    include(Catch)
    catch_discover_tests(tests DISCOVERY_MODE PRE_TEST)
endif()