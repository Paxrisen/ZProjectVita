cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain")
endif()
project(zvita C CXX)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)
set(Z_VER "1.0" CACHE STRING "")
set(Z_SFO "01.00")
# gen/ enthaelt aus Z.exe uebersetzten Spielcode: diese VPK ist nur privat
file(GLOB GEN CONFIGURE_DEPENDS gen/z_*.c)
add_executable(zvita ${GEN} src/z_core.c src/z_libc.c src/z_sdl.c src/z_gl.c src/z_port.c src/z_ui.c src/z_input.c src/z_menu.c src/z_png.c src/z_net.c src/z_vnet.c src/z_chat.c src/plat_vita.c)
target_include_directories(zvita PRIVATE src gen)
target_compile_definitions(zvita PRIVATE Z_VERSION="${Z_VER}")
target_compile_options(zvita PRIVATE -mcpu=cortex-a9 -mfpu=neon -mthumb -O2 -fno-strict-aliasing -fwrapv -ffp-contract=off -Wno-unused-label)
set_source_files_properties(${GEN} PROPERTIES COMPILE_OPTIONS -w)
target_link_options(zvita PRIVATE -Wl,-Map=${CMAKE_BINARY_DIR}/zvita.map)
target_link_libraries(zvita vorbisfile vorbis ogg vitaGL vitashark SceShaccCgExt SceShaccCg_stub mathneon taihen_stub
  SceKernelDmacMgr_stub SceGxm_stub SceDisplay_stub SceCommonDialog_stub SceAppMgr_stub SceAppUtil_stub SceCtrl_stub SceTouch_stub
  SceNet_stub SceNetCtl_stub ScePspnetAdhoc_stub SceIme_stub SceAudio_stub SceAudioIn_stub SceSysmodule_stub ScePower_stub z stdc++ m)
vita_create_self(eboot.bin zvita UNSAFE)
vita_create_vpk(Z-Vita_v${Z_VER}.vpk ZVIT00001 eboot.bin VERSION ${Z_SFO} NAME "Z-Vita"
  FILE pkg/sce_sys/icon0.png sce_sys/icon0.png FILE pkg/sce_sys/pic0.png sce_sys/pic0.png
  FILE pkg/sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
  FILE pkg/sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
  FILE pkg/sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml)
