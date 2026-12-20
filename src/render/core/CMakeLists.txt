anasa_add_module(
    render-contracts
    HEADER_ONLY
    SOURCES
        IChunkVersionReader.hpp
        IRenderKernel.hpp
        ITileRenderer.hpp
        RenderConstants.hpp
        RenderLayout.hpp
        RenderTypes.hpp
)

anasa_add_module(
    renderer
    SOURCES
        PcmRenderKernel.hpp
        RenderCancellation.cpp
        RenderCancellation.hpp
        RenderFrameUtils.hpp
        Renderer.cpp
        Renderer.hpp
        RenderSettings.hpp
        VersionTable.cpp
        VersionTable.hpp
)

target_link_libraries(render-contracts INTERFACE audio-buffer Threads::Threads)
target_link_libraries(renderer PUBLIC render-contracts)