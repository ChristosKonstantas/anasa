anasa_add_module(
    inference-contracts
    SOURCES
        IInferenceBackend.hpp
        IInferenceSession.hpp
        InferenceCancelled.cpp
        InferenceCancelled.hpp
        InferenceTarget.hpp
        InferenceTensor.cpp
        InferenceTensor.hpp
        InferenceTypes.cpp
        InferenceTypes.hpp
)

anasa_add_module(
    inference
    SOURCES
        InferenceBackendFactory.cpp
        InferenceBackendFactory.hpp
)

target_link_libraries(inference PUBLIC inference-contracts)

if(OPENVPI)
    add_subdirectory(onnx)
    target_link_libraries(inference PRIVATE onnx-backend)
    target_compile_definitions(inference PUBLIC ANASA_ONNXRUNTIME)
endif()