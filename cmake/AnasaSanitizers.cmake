set(ANASA_SANITIZER "none" CACHE STRING "Runtime checks: none, address, address-undefined, or thread")
set_property(CACHE ANASA_SANITIZER PROPERTY STRINGS none address address-undefined thread)

if(ANASA_SANITIZER STREQUAL "none")
    return()
endif()

if(NOT ANASA_SANITIZER MATCHES "^(address|address-undefined|thread)$")
    message(FATAL_ERROR "Unknown ANASA_SANITIZER: ${ANASA_SANITIZER}")
endif()

# MSVC supports AddressSanitizer only. It has no ThreadSanitizer and no UBSan.
if(MSVC)
    if(NOT ANASA_SANITIZER STREQUAL "address")
        message(FATAL_ERROR "MSVC supports only ANASA_SANITIZER=address. For thread or address-undefined, build on Linux or WSL with GCC or Clang.")
    endif()

    add_compile_options(/fsanitize=address /Zi)
    add_link_options(/INCREMENTAL:NO /DEBUG)

    # /RTC run-time checks are incompatible with /fsanitize=address (Debug adds /RTC1 by default).
    foreach(anasaFlagsVariable CMAKE_CXX_FLAGS_DEBUG CMAKE_C_FLAGS_DEBUG)
        string(REGEX REPLACE "/RTC[1csu]*" "" ${anasaFlagsVariable} "${${anasaFlagsVariable}}")
    endforeach()

    message(STATUS "ANASA sanitizer: ${ANASA_SANITIZER} (MSVC)")
    return()
endif()

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR
   NOT CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    message(FATAL_ERROR "ANASA sanitizer builds currently require Linux with GCC or Clang, or MSVC with ANASA_SANITIZER=address. On Windows, use WSL for thread.")
endif()

if(ANASA_SANITIZER STREQUAL "address")
    set(anasaSanitizerFlag "-fsanitize=address")
elseif(ANASA_SANITIZER STREQUAL "address-undefined")
    set(anasaSanitizerFlag "-fsanitize=address,undefined")
else()
    set(anasaSanitizerFlag "-fsanitize=thread")
endif()

# Apply before add_subdirectory(): instrument project libraries and executables.
add_compile_options(
    ${anasaSanitizerFlag}
    -O1
    -g
    -fno-omit-frame-pointer
    -fno-optimize-sibling-calls
)

# The final executables must link the matching sanitizer runtime.
add_link_options(${anasaSanitizerFlag})

if(ANASA_SANITIZER STREQUAL "address-undefined")
    add_compile_options(-fno-sanitize-recover=undefined)
endif()

message(STATUS "ANASA sanitizer: ${ANASA_SANITIZER}")