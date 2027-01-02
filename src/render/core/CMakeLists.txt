anasa_add_module(
    render-contracts
    SOURCES
        IChunkVersionReader.hpp
        IRenderKernel.hpp
        ISegmentRenderer.hpp
        ITileRenderer.hpp
        RenderConstants.hpp
        RenderLayout.cpp
        RenderLayout.hpp
        RenderTypes.cpp
        RenderTypes.hpp
        SegmentRenderTypes.hpp
        SegmentTileRenderer.hpp
        SegmentTileRenderer.cpp
)

anasa_add_module(
    renderer
    SOURCES
        PcmRenderKernel.cpp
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

target_link_libraries(render-contracts PUBLIC audio-buffer Threads::Threads)
target_link_libraries(renderer PUBLIC render-contracts)