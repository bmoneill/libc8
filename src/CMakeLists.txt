project("libc8" C)

# Global Parameters

set(PROJECT_NAME "libc8")
set(LIBRARY_NAME "c8")

include(GNUInstallDirs)


set(LIBRARY_BASE_PATH ".")

include_directories(
 "${LIBRARY_BASE_PATH}"
)

set(LIBRARY_PUBLIC_SRC
 "${LIBRARY_BASE_PATH}/c8/chip8.c"
 "${LIBRARY_BASE_PATH}/c8/decode.c"
 "${LIBRARY_BASE_PATH}/c8/encode.c"
 "${LIBRARY_BASE_PATH}/c8/font.c"
 "${LIBRARY_BASE_PATH}/c8/graphics.c"
)

set(LIBRARY_PRIVATE_SRC
 "${LIBRARY_BASE_PATH}/c8/private/debug.c"
 "${LIBRARY_BASE_PATH}/c8/private/exception.c"
 "${LIBRARY_BASE_PATH}/c8/private/instruction.c"
 "${LIBRARY_BASE_PATH}/c8/private/symbol.c"
 "${LIBRARY_BASE_PATH}/c8/private/util.c"
)

set(LIBRARY_PUBLIC_HEADERS
 "${LIBRARY_BASE_PATH}/c8/chip8.h"
 "${LIBRARY_BASE_PATH}/c8/common.h"
 "${LIBRARY_BASE_PATH}/c8/decode.h"
 "${LIBRARY_BASE_PATH}/c8/encode.h"
 "${LIBRARY_BASE_PATH}/c8/font.h"
 "${LIBRARY_BASE_PATH}/c8/graphics.h"
)

set(LIBRARY_PRIVATE_HEADERS
 "${LIBRARY_BASE_PATH}/c8/private/debug.h"
 "${LIBRARY_BASE_PATH}/c8/private/exception.h"
 "${LIBRARY_BASE_PATH}/c8/private/instruction.h"
 "${LIBRARY_BASE_PATH}/c8/private/symbol.h"
 "${LIBRARY_BASE_PATH}/c8/private/util.h"
)

if(SDL2)
  find_package(SDL2 REQUIRED)
  find_package(SDL2_mixer REQUIRED)
  list(APPEND LIBRARY_PRIVATE_SRC "${LIBRARY_BASE_PATH}/c8/private/graphics_sdl2.c")
elseif(NCURSES)
  if(X11)
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -DX11")
  endif()
  list(APPEND LIBRARY_PRIVATE_SRC "${LIBRARY_BASE_PATH}/c8/private/graphics_ncurses.c")
else()
  list(APPEND LIBRARY_PRIVATE_SRC "${LIBRARY_BASE_PATH}/c8/private/graphics_none.c")
endif()


add_library (
 ${LIBRARY_NAME} SHARED ${LIBRARY_PUBLIC_SRC} ${LIBRARY_PRIVATE_SRC}
)

add_library (
 ${LIBRARY_NAME}_static STATIC ${LIBRARY_PUBLIC_SRC} ${LIBRARY_PRIVATE_SRC}
)

if(SDL2 AND HOMEBREW)
  target_include_directories(${LIBRARY_NAME} PRIVATE "/opt/homebrew/include")
  target_include_directories(${LIBRARY_NAME}_static PRIVATE "/opt/homebrew/include")
endif()

if(APPLE AND HOMEBREW)
  target_compile_options(${LIBRARY_NAME} PRIVATE "-DAPPLE")
  target_compile_options(${LIBRARY_NAME}_static PRIVATE "-DAPPLE")
endif()

if(TEST)
  set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -DTEST")
  target_compile_options(${LIBRARY_NAME} PRIVATE "-fprofile-arcs" "-ftest-coverage")
  target_link_options(${LIBRARY_NAME} PRIVATE "-fprofile-arcs" "-ftest-coverage")
  target_compile_options(${LIBRARY_NAME}_static PRIVATE "-fprofile-arcs" "-ftest-coverage")
  target_link_options(${LIBRARY_NAME}_static PRIVATE "-fprofile-arcs" "-ftest-coverage")
endif()

if(SDL2)
  target_link_libraries(${LIBRARY_NAME} PRIVATE SDL2::SDL2 SDL2_mixer::SDL2_mixer)
  target_link_libraries(${LIBRARY_NAME}_static PRIVATE SDL2::SDL2 SDL2_mixer::SDL2_mixer)
elseif(NCURSES)
  target_link_libraries(${LIBRARY_NAME} PRIVATE ncurses)
  target_link_libraries(${LIBRARY_NAME}_static PRIVATE ncurses)

  if(X11)
    target_link_libraries(${LIBRARY_NAME} PRIVATE X11)
    target_link_libraries(${LIBRARY_NAME}_static PRIVATE X11)
  endif()
endif()

# Compiler definitions
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -g")

# Library installation directives
INSTALL (
    TARGETS ${LIBRARY_NAME}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

foreach(header IN LISTS LIBRARY_PUBLIC_HEADERS)
  get_filename_component(header_name ${header} NAME)
  install(FILES ${header} DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/c8 RENAME ${header_name})
endforeach()
