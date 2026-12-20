anasa_add_module(
    singing-voice
    SOURCES
        IPhraseRenderer.hpp
        PhraseRenderTypes.hpp
        PreparedSingingTimeline.hpp
        PhraseTileRenderer.cpp
        PhraseTileRenderer.hpp
)

target_link_libraries(singing-voice PUBLIC renderer)

if(OPENVPI)
    add_subdirectory(openvpi)
endif()