# Copies the ONNX Runtime SDK DLLs next to a target's executable on Windows.
# Windows also ships an older onnxruntime.dll in System32, so the SDK DLLs must sit next to the .exe to load first.
# Does nothing on other platforms, where the library is found through its link path.
function(anasa_copy_onnxruntime_dlls TARGET_NAME)

    if(NOT WIN32)
        return()
    endif()

    file(GLOB ONNXRUNTIME_DLLS CONFIGURE_DEPENDS "${ONNXRUNTIME_ROOT}/lib/*.dll")

    if(NOT ONNXRUNTIME_DLLS)
        message(FATAL_ERROR "No ONNX Runtime DLLs found under ONNXRUNTIME_ROOT/lib")
    endif()

    add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${ONNXRUNTIME_DLLS} "$<TARGET_FILE_DIR:${TARGET_NAME}>"
        VERBATIM
    )

endfunction()