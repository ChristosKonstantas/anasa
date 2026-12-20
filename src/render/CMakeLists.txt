add_subdirectory(core)

target_sources(renderer
    PRIVATE
        IPhraseRenderer.hpp
        PhraseRenderTypes.hpp
        kernels/SyntheticRenderKernel.cpp
        kernels/SyntheticRenderKernel.hpp
        PreparedSingingTimeline.hpp
        PhraseTileRenderer.hpp
        PhraseTileRenderer.cpp
)

if(OPENVPI)
    add_subdirectory(openvpi)
endif()