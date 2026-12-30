function(add_libc8_test name)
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
  target_link_libraries(${name}_tests c8 Unity)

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
add_libc8_test(font)
add_libc8_test(graphics)
add_libc8_test(instruction)
add_libc8_test(simulate)
add_libc8_test(symbol)
add_libc8_test(util)

if(SDL2)
  find_package(SDL2 REQUIRED)
  find_package(SDL2_mixer REQUIRED)
  add_libc8_test(graphics_sdl2)
  target_link_libraries(graphics_sdl2_tests SDL2::SDL2 SDL2_mixer::SDL2_mixer)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_libc8_test(debug_linux)
  add_libc8_test(exception)
  add_libc8_test(font_linux)
endif()
