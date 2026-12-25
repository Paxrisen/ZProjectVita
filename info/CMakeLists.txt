# Hinweis-VPK fuer VitaDB (ohne Spielcode): cmake -S info -B build/info && cmake --build build/info
cmake_minimum_required(VERSION 3.10)
set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "")
project(zinfo C)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O2 -Wall -Wl,-q")
add_executable(zinfo main.c)
target_link_libraries(zinfo z SceAppUtil_stub SceCtrl_stub SceDisplay_stub)
set(S ${CMAKE_SOURCE_DIR}/../pkg/sce_sys)
vita_create_self(eboot.bin zinfo)
vita_create_vpk(Z-Vita-Info_1.0.vpk ZVIT00002 eboot.bin VERSION 01.00 NAME "Z-Vita Setup"
  FILE ${S}/icon0.png sce_sys/icon0.png FILE ${S}/pic0.png sce_sys/pic0.png
  FILE ${S}/livearea/contents/bg.png sce_sys/livearea/contents/bg.png FILE ${S}/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
  FILE ${S}/livearea/contents/template.xml sce_sys/livearea/contents/template.xml)
