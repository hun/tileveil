cmake_minimum_required(VERSION 3.16)

# --- Golden model library (no SDL, no hardware dependencies) --------------
add_library(tileveil_model STATIC
  src/frame.cpp
  src/tileveil.cpp
)
target_include_directories(tileveil_model PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_compile_options(tileveil_model PRIVATE -Wall -Wextra)

# --- Tile-native UI toolkit (C11 core, header-only C++ wrapper) ------------
add_library(ui_toolkit STATIC
  ${CMAKE_SOURCE_DIR}/toolkit/src/ui_toolkit.c
)
target_include_directories(ui_toolkit PUBLIC
  ${CMAKE_SOURCE_DIR}/toolkit/include
)
target_compile_options(ui_toolkit PRIVATE -Wall -Wextra)
set_target_properties(ui_toolkit PROPERTIES
  C_STANDARD 11
  C_STANDARD_REQUIRED ON
  C_EXTENSIONS OFF
)

# --- Tests -----------------------------------------------------------------
enable_testing()

add_executable(test_tileveil_model tests/test_tileveil_model.cpp)
target_link_libraries(test_tileveil_model PRIVATE tileveil_model)
target_compile_options(test_tileveil_model PRIVATE -Wall -Wextra)
add_test(NAME test_tileveil_model COMMAND test_tileveil_model)

add_executable(test_upscale tests/test_upscale.cpp)
target_link_libraries(test_upscale PRIVATE tileveil_model)
target_compile_options(test_upscale PRIVATE -Wall -Wextra)
add_test(NAME test_upscale COMMAND test_upscale)

file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/screens)
add_executable(test_tileveil_screens tests/test_tileveil_screens.cpp)
target_link_libraries(test_tileveil_screens PRIVATE tileveil_model ui_toolkit)
target_compile_options(test_tileveil_screens PRIVATE -Wall -Wextra)
add_test(NAME test_tileveil_screens
         COMMAND test_tileveil_screens ${CMAKE_CURRENT_BINARY_DIR}/screens)

add_executable(test_ui_toolkit tests/test_ui_toolkit.cpp)
target_link_libraries(test_ui_toolkit PRIVATE tileveil_model ui_toolkit)
target_compile_options(test_ui_toolkit PRIVATE -Wall -Wextra)
add_test(NAME test_ui_toolkit COMMAND test_ui_toolkit)

# --- SDL2 demo app (built only if SDL2 is available via pkg-config) --------
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
  pkg_check_modules(SDL2 QUIET IMPORTED_TARGET sdl2)
endif()

if(TARGET PkgConfig::SDL2)
  add_executable(tileveil_demo apps/tileveil_demo.cpp)
  target_link_libraries(tileveil_demo PRIVATE tileveil_model ui_toolkit PkgConfig::SDL2)
  target_compile_options(tileveil_demo PRIVATE -Wall -Wextra)
else()
  message(STATUS "SDL2 not found via pkg-config -- skipping tileveil_demo")
endif()

# --- RTL / Verilator tests --------------------------------------------------
find_program(VERILATOR_EXECUTABLE verilator)
if(VERILATOR_EXECUTABLE)
  set(TILEVEIL_RTL_DIR ${CMAKE_SOURCE_DIR}/rtl)
  set(TILEVEIL_RTL_SOURCES
    ${TILEVEIL_RTL_DIR}/cheby/gen/tileveil_regs.v
    ${TILEVEIL_RTL_DIR}/tileveil_aperture.v
    ${TILEVEIL_RTL_DIR}/tileveil_ram_sdp.v
    ${TILEVEIL_RTL_DIR}/tileveil_pattern_ram.v
    ${TILEVEIL_RTL_DIR}/tileveil_stream_out.v
    ${TILEVEIL_RTL_DIR}/tileveil_core.v
    ${TILEVEIL_RTL_DIR}/tileveil_top.v
  )
  set(TILEVEIL_TB_DIR ${TILEVEIL_RTL_DIR}/tb/verilator)

  function(add_verilator_test test_name top_module tb_source)
    set(obj_dir ${CMAKE_CURRENT_BINARY_DIR}/verilator/${test_name})
    set(out_bin ${obj_dir}/V${top_module})
    file(MAKE_DIRECTORY ${obj_dir})
    add_custom_command(
      OUTPUT ${out_bin}
      COMMAND ${CMAKE_COMMAND} -E make_directory ${obj_dir}
      COMMAND ${VERILATOR_EXECUTABLE} --cc --exe --build -j 0
              -Wall -Wno-fatal
              --top-module ${top_module}
              -Mdir ${obj_dir}
              -CFLAGS "-O2 -std=c++17 -I${TILEVEIL_RTL_DIR}/cheby/gen -I${CMAKE_CURRENT_SOURCE_DIR}/include -I${CMAKE_SOURCE_DIR}/toolkit/include"
              ${ARGN} ${tb_source}
      DEPENDS ${ARGN} ${tb_source}
              ${TILEVEIL_TB_DIR}/tileveil_tb.hpp
              ${TILEVEIL_TB_DIR}/tileveil_hw_adapter.hpp
              ${CMAKE_SOURCE_DIR}/toolkit/include/ui_toolkit.h
              ${CMAKE_SOURCE_DIR}/toolkit/include/ui_toolkit.hpp
      WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
      COMMENT "Building Verilator test ${test_name} (${top_module})"
      VERBATIM
    )
    add_custom_target(${test_name}_build ALL DEPENDS ${out_bin})
    add_test(NAME ${test_name} COMMAND ${out_bin})
  endfunction()

  add_verilator_test(rtl_tileveil tileveil_top
    ${TILEVEIL_TB_DIR}/tb_tileveil.cpp
    ${TILEVEIL_RTL_SOURCES}
    ${CMAKE_CURRENT_SOURCE_DIR}/src/tileveil.cpp)
  add_verilator_test(rtl_tileveil_toolkit tileveil_top
    ${TILEVEIL_TB_DIR}/tb_tileveil_toolkit.cpp
    ${TILEVEIL_RTL_SOURCES}
    ${CMAKE_CURRENT_SOURCE_DIR}/src/frame.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/tileveil.cpp
    ${CMAKE_SOURCE_DIR}/toolkit/src/ui_toolkit.c)
  add_verilator_test(rtl_tileveil_vga tileveil_vga_top
    ${TILEVEIL_TB_DIR}/tb_vga.cpp
    ${TILEVEIL_RTL_DIR}/tileveil_vga_top.v
    ${TILEVEIL_RTL_DIR}/tileveil_vga_bridge.v
    ${TILEVEIL_RTL_SOURCES}
    ${CMAKE_CURRENT_SOURCE_DIR}/src/frame.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/tileveil.cpp)

  if(TARGET PkgConfig::SDL2)
    string(REPLACE ";" " " SDL2_CFLAGS_STR "${SDL2_CFLAGS}")
    string(REPLACE ";" " " SDL2_LDFLAGS_STR "${SDL2_LDFLAGS}")

    function(add_verilator_tileveil_sdl_app app_name app_source)
      set(obj_dir ${CMAKE_CURRENT_BINARY_DIR}/verilator/${app_name})
      set(out_bin ${obj_dir}/${app_name})
      file(MAKE_DIRECTORY ${obj_dir})
      add_custom_command(
        OUTPUT ${out_bin}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${obj_dir}
        COMMAND ${VERILATOR_EXECUTABLE} --cc --exe --build -j 0
                -Wall -Wno-fatal
                --top-module tileveil_top
                -Mdir ${obj_dir}
                -o ${app_name}
                -CFLAGS "-O2 -std=c++17 -DTILEVEIL_RTL_BACKEND -I${TILEVEIL_RTL_DIR}/cheby/gen -I${CMAKE_CURRENT_SOURCE_DIR}/include -I${TILEVEIL_TB_DIR} -I${CMAKE_SOURCE_DIR}/toolkit/include ${SDL2_CFLAGS_STR}"
                -LDFLAGS "-Wl,--no-as-needed ${SDL2_LDFLAGS_STR}"
                ${TILEVEIL_RTL_SOURCES} ${ARGN} ${app_source}
        DEPENDS ${TILEVEIL_RTL_SOURCES} ${ARGN} ${app_source}
                ${CMAKE_CURRENT_SOURCE_DIR}/apps/sdl_util.hpp
                ${CMAKE_CURRENT_SOURCE_DIR}/include/upscale.hpp
                ${CMAKE_CURRENT_SOURCE_DIR}/include/tileveil_screens.hpp
                ${CMAKE_CURRENT_SOURCE_DIR}/include/tileveil_ui_backend.hpp
                ${CMAKE_CURRENT_SOURCE_DIR}/include/tileveil.hpp
                ${CMAKE_CURRENT_SOURCE_DIR}/include/tileveil_regmap.hpp
                ${CMAKE_SOURCE_DIR}/toolkit/include/ui_toolkit.h
                ${CMAKE_SOURCE_DIR}/toolkit/include/ui_toolkit.hpp
                ${TILEVEIL_TB_DIR}/tileveil_tb.hpp
                ${TILEVEIL_TB_DIR}/tileveil_hw_adapter.hpp
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        COMMENT "Building TileVeil RTL SDL app ${app_name}"
        VERBATIM
      )
      add_custom_target(${app_name}_build ALL DEPENDS ${out_bin})
    endfunction()

    add_verilator_tileveil_sdl_app(tileveil_demo_rtl
      ${CMAKE_CURRENT_SOURCE_DIR}/apps/tileveil_demo.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/src/frame.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/src/tileveil.cpp
      ${CMAKE_SOURCE_DIR}/toolkit/src/ui_toolkit.c)

    add_test(NAME rtl_tileveil_demo_hil
      COMMAND ${CMAKE_CURRENT_BINARY_DIR}/verilator/tileveil_demo_rtl/tileveil_demo_rtl
              --headless --screen all
              --outdir ${CMAKE_CURRENT_BINARY_DIR}/verilator/tileveil_demo_rtl)
    add_test(NAME rtl_tileveil_demo_sdl
      COMMAND ${CMAKE_CURRENT_BINARY_DIR}/verilator/tileveil_demo_rtl/tileveil_demo_rtl
              --screen menu --frames 1 --scale 2)
    set_tests_properties(rtl_tileveil_demo_sdl PROPERTIES
      ENVIRONMENT "SDL_VIDEODRIVER=dummy")
  endif()
else()
  message(STATUS "Verilator not found -- skipping RTL tests")
endif()
