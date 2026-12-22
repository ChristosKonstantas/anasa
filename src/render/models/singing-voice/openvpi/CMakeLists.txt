find_package(Threads REQUIRED)

anasa_add_module(
    openvpi-renderer
    SOURCES
        OpenVpiRenderer.hpp
        OpenVpiRenderer.cpp
)

target_link_libraries(openvpi-renderer
    PUBLIC
        singing-voice
        anasa-onnxruntime
    PRIVATE
        Threads::Threads
)

if(MSVC)
    target_compile_options(openvpi-renderer PRIVATE /W4 /permissive-)
    target_compile_definitions(openvpi-renderer PUBLIC NOMINMAX)
else()
    target_compile_options(openvpi-renderer PRIVATE -Wall -Wextra -Wpedantic)
endif()