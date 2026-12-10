cmake_minimum_required(VERSION 3.24)
project(maui_mallard_revived C)
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "The game is 32-bit: configure with -A Win32")
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Shaders of present.c, compiled at build time (no d3dcompiler_47.dll needed when playing)
file(GLOB FXC_CANDIDATES "$ENV{ProgramFiles\(x86\)}/Windows Kits/10/bin/10.*/x64/fxc.exe")
list(SORT FXC_CANDIDATES COMPARE NATURAL ORDER DESCENDING)
if(NOT FXC_CANDIDATES)
  message(FATAL_ERROR "fxc.exe not found: install the Windows 10/11 SDK")
endif()
list(GET FXC_CANDIDATES 0 FXC)
set(SHADER_DIR ${CMAKE_BINARY_DIR}/shaders)
foreach(stage vs ps)
  add_custom_command(OUTPUT ${SHADER_DIR}/present_${stage}.h
    COMMAND ${CMAKE_COMMAND} -E make_directory ${SHADER_DIR}
    COMMAND ${FXC} /nologo /T ${stage}_4_0 /E ${stage} /O3 /Vn present_${stage} /Fh ${SHADER_DIR}/present_${stage}.h
            ${CMAKE_CURRENT_SOURCE_DIR}/src/present.hlsl
    DEPENDS src/present.hlsl VERBATIM)
endforeach()

# Our WDIR62F.dll: goes next to coldshdw.exe in place of SciTech's WinDirect. It is also the game's WinG and PM
# (see src/main.c).
add_library(WDIR62F SHARED src/main.c src/wing.c src/windirect.c src/present.c src/input.c src/cdaudio.c src/log.c
            src/WDIR62F.def ${SHADER_DIR}/present_vs.h ${SHADER_DIR}/present_ps.h)
set_target_properties(WDIR62F PROPERTIES OUTPUT_NAME WDIR62F RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/out
                      ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
target_include_directories(WDIR62F PRIVATE ${SHADER_DIR})
target_compile_definitions(WDIR62F PRIVATE WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS _WIN32_WINNT=0x0A00)
target_compile_options(WDIR62F PRIVATE /W3 /utf-8 /fp:fast)
target_link_libraries(WDIR62F PRIVATE winmm d3d11 dxgi dxguid)

# Our PMPRO62F.dll: forwards SciTech PM to WDIR62F.dll.
add_library(PMPRO62F SHARED src/pmpro.c)
set_target_properties(PMPRO62F PROPERTIES OUTPUT_NAME PMPRO62F RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/out
                      ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
target_link_options(PMPRO62F PRIVATE /NOENTRY)

# Test tool: runs a program on a hidden desktop of its own (tools/run_test.ps1).
add_executable(deskrun ../tools/deskrun.c)
set_target_properties(deskrun PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/out)
target_compile_definitions(deskrun PRIVATE _CRT_SECURE_NO_WARNINGS)
target_link_libraries(deskrun PRIVATE user32 gdi32)
