anasa_add_module(
    playback
    SOURCES
        PlaybackState.hpp
        PlaybackTimeline.hpp
        PlaybackProtocol.hpp
        PlaybackProtocol.cpp
        PlaybackController.hpp
        PlaybackController.cpp
        BackgroundRenderGate.hpp
        BackgroundRenderGate.cpp
)

target_link_libraries(playback PUBLIC sync)