add_subdirectory(core)
add_subdirectory(models)

target_sources(renderer
    PRIVATE
        IPhraseRenderer.hpp
        PhraseRenderTypes.hpp
        PreparedSingingTimeline.hpp
        PhraseTileRenderer.hpp
        PhraseTileRenderer.cpp
)

if(OPENVPI)
    add_subdirectory(openvpi)
endif()