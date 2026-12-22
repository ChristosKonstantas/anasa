find_package(Threads REQUIRED)

set(ONNXRUNTIME_ROOT "" CACHE PATH "Extracted ONNX Runtime CPU SDK")

find_path(ONNXRUNTIME_INCLUDE_DIR onnxruntime_cxx_api.h
    PATHS "${ONNXRUNTIME_ROOT}/include" NO_DEFAULT_PATH REQUIRED)

find_library(ONNXRUNTIME_LIBRARY NAMES onnxruntime
    PATHS "${ONNXRUNTIME_ROOT}/lib" NO_DEFAULT_PATH REQUIRED)

add_library(anasa-onnxruntime INTERFACE)

target_include_directories(anasa-onnxruntime SYSTEM INTERFACE "${ONNXRUNTIME_INCLUDE_DIR}")

target_link_libraries(anasa-onnxruntime INTERFACE "${ONNXRUNTIME_LIBRARY}")

anasa_add_module(
    onnx-backend
    SOURCES
        OnnxBackend.cpp
        OnnxBackend.hpp
        OnnxSession.cpp
        OnnxSession.hpp
)

target_link_libraries(onnx-backend
    PUBLIC
        inference-contracts
        anasa-onnxruntime
    PRIVATE
        Threads::Threads
)

if(MSVC)
    target_compile_options(onnx-backend PRIVATE /W4 /permissive-)
    target_compile_definitions(onnx-backend PUBLIC NOMINMAX)
else()
    target_compile_options(onnx-backend PRIVATE -Wall -Wextra -Wpedantic)
endif()