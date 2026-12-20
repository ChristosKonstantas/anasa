anasa_add_module(
    synthetic-model
    SOURCES
        SyntheticRenderKernel.cpp
        SyntheticRenderKernel.hpp
)

target_link_libraries(synthetic-model PUBLIC render-contracts)