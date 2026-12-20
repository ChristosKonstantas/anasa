anasa_add_module(
    singing-voice
    SOURCES
        IPhraseRenderer.hpp
        PhraseRenderTypes.cpp
        PhraseRenderTypes.hpp
        PreparedSingingTimeline.cpp
        PreparedSingingTimeline.hpp
        PhraseTileRenderer.cpp
        PhraseTileRenderer.hpp
)

target_link_libraries(singing-voice PUBLIC renderer)

if(OPENVPI)
    add_subdirectory(openvpi)
endif()