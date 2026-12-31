# Tests are linked to the shared library, unless another one is given after name
function(add_libc8_test name)
  set(library c8)
  if(ARGC GREATER 1)
    set(library ${ARGV1})
  endif()
  set(test_src "${CMAKE_CURRENT_SOURCE_DIR}/test_${name}.c")
  set(runner_src "${CMAKE_CURRENT_BINARY_DIR}/test_${name}_runner.c")

  add_custom_command(
        OUTPUT ${runner_src}
        COMMAND ruby ${CMAKE_SOURCE_DIR}/external/Unity/auto/generate_test_runner.rb ${test_src} ${runner_src}
        DEPENDS ${test_src} ${CMAKE_SOURCE_DIR}/external/Unity/auto/generate_test_runner.rb
        COMMENT "Generating ${runner_src}"
    )

  # Define the test executable
  add_executable(${name}_tests ${test_src} ${runner_src})
  target_include_directories(${name}_tests PRIVATE ${CMAKE_SOURCE_DIR}/test)
  target_link_libraries(${name}_tests ${library} Unity)

  # Register as a CTest test
  add_test(NAME ${name} COMMAND ${name}_tests)

  # On Windows the shared c8.dll must be on PATH for the test executable to load it.
  set_tests_properties(${name} PROPERTIES
    ENVIRONMENT "PATH=$<TARGET_FILE_DIR:c8>;$ENV{PATH}"
  )
endfunction()

add_libc8_test(chip8)
add_libc8_test(debug)
add_libc8_test(decode)
add_libc8_test(encode)
add_libc8_test(encode_decode)
if(NOT WIN32)
  add_libc8_test(exception)
endif()
add_libc8_test(font)
add_libc8_test(graphics)
add_libc8_test(instruction)
add_libc8_test(simulate)
# Static, so that the graphics functions in test_suite.c are also used by the
# instructions. Overriding functions of a shared library only works on Linux.
add_libc8_test(suite c8_static)
add_libc8_test(symbol)
add_libc8_test(util)

# The coverage flags of the static library are private, so link its runtime here
target_link_options(suite_tests PRIVATE "-fprofile-arcs" "-ftest-coverage")

# test_suite runs the ROMs of https://github.com/Timendus/chip8-test-suite
target_compile_definitions(suite_tests PRIVATE
  "C8_SUITE_DIR=\"${CMAKE_SOURCE_DIR}/external/chip8-test-suite/bin\""
  "C8_SUITE_SCREENS=\"${CMAKE_CURRENT_SOURCE_DIR}/data/suite\""
)

if(SDL2)
  find_package(SDL2 REQUIRED)
  find_package(SDL2_mixer REQUIRED)
  add_libc8_test(graphics_sdl2)
  target_link_libraries(graphics_sdl2_tests SDL2::SDL2 SDL2_mixer::SDL2_mixer)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_libc8_test(debug_linux)
  add_libc8_test(font_linux)
endif()

# Check that the public headers can be used from C++, if there is a C++ compiler.
# This is only compiled: test_cplusplus.cpp fails to build if a guard is missing.
include(CheckLanguage)
check_language(CXX)
if(CMAKE_CXX_COMPILER)
  enable_language(CXX)
  add_library(cplusplus_tests OBJECT test_cplusplus.cpp)
  set_target_properties(cplusplus_tests PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON)
endif()
