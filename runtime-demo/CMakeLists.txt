add_executable(main
    main.cpp
    RuntimeDemo.cpp
    RuntimeDemo.hpp
)
target_link_libraries(main PRIVATE engine singing-voice)

if(OPENVPI)
    target_compile_definitions(main PRIVATE ANASA_OPENVPI)
    target_link_libraries(main PRIVATE openvpi-renderer)
    anasa_copy_onnxruntime_dlls(main)
endif()