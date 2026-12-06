# dsk2img, a program for the development machine (not the Mac). Built by
# cmake/DiskImage.cmake as a separate project, without Retro68's
# toolchain file, so it uses this computer's C compiler (ADR-0025).
cmake_minimum_required(VERSION 3.14)
project(dsk2img C)

add_executable(dsk2img dsk2img.c)
