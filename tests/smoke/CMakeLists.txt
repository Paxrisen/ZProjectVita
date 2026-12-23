cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain")
endif()
project(ztest C CXX)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)
find_package(SDL2 REQUIRED)
find_package(SDL2_mixer REQUIRED)
add_executable(ztest main.c)
target_link_libraries(ztest SDL2_mixer::SDL2_mixer-static SDL2::SDL2-static vitaGL vitashark SceShaccCgExt
  SceShaccCg_stub mathneon taihen_stub SceKernelDmacMgr_stub SceGxm_stub SceDisplay_stub SceCommonDialog_stub
  SceAppMgr_stub SceCtrl_stub SceTouch_stub SceAudio_stub SceAudioIn_stub SceSysmodule_stub SceMotion_stub
  SceHid_stub SceIme_stub stdc++ m)
vita_create_self(eboot.bin ztest UNSAFE)
vita_create_vpk(ztest.vpk ZPVT00001 eboot.bin VERSION 01.00 NAME "Z-Vita Werkzeugtest")
