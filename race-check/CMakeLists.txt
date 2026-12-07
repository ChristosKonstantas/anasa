# Concurrency stress executable. Meaningful race reports need a sanitizer build:
#   Linux  : -DANASA_SANITIZER=thread             (ThreadSanitizer, data races)
#            -DANASA_SANITIZER=address-undefined  (AddressSanitizer + UBSan)
#   Windows: -DANASA_SANITIZER=address            (MSVC AddressSanitizer; MSVC has no TSan)
set(RACE_CHECK_SOURCES
    main.cpp
    RaceCheck.cpp
    RaceCheck.hpp
    RaceCheckSettings.hpp
    StressResult.hpp
    IStressScenario.hpp
    FailureLog.cpp
    FailureLog.hpp
    Watchdog.cpp
    Watchdog.hpp
    SpscQueueStress.cpp
    SpscQueueStress.hpp
    WakeSignalStress.cpp
    WakeSignalStress.hpp
    ExecutorStress.cpp
    ExecutorStress.hpp
    EngineStress.cpp
    EngineStress.hpp
)

add_executable(race-check ${RACE_CHECK_SOURCES})

target_link_libraries(race-check PRIVATE engine Threads::Threads)

if(MSVC)
    target_compile_options(race-check PRIVATE /W4 /permissive-)
else()
    target_compile_options(race-check PRIVATE -Wall -Wextra -Wpedantic)
endif()

set_target_properties(race-check PROPERTIES FOLDER "Tools")

source_group(
    TREE "${CMAKE_CURRENT_SOURCE_DIR}"
    PREFIX "race-check"
    FILES ${RACE_CHECK_SOURCES}
)

# With BUILD_TESTS=ON, ctest runs the short profile next to the unit tests.
if(BUILD_TESTS)
    add_test(NAME race-check COMMAND race-check --quick)
    set_tests_properties(race-check PROPERTIES TIMEOUT 900)
endif()