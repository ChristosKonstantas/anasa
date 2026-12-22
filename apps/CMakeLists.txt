add_executable(anasa-inference-benchmark mainInferenceBenchmark.cpp InferenceBenchmark.cpp InferenceBenchmark.hpp WaveWriter.hpp)

target_link_libraries(anasa-inference-benchmark PRIVATE openvpi-renderer renderer)

if(MSVC)
    target_compile_options(anasa-inference-benchmark PRIVATE /W4 /permissive-)
else()
    target_compile_options(anasa-inference-benchmark PRIVATE -Wall -Wextra -Wpedantic)
endif()

anasa_copy_onnxruntime_dlls(anasa-inference-benchmark)