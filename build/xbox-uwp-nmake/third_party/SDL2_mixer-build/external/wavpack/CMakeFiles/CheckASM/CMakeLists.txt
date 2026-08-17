cmake_minimum_required(VERSION 4.0.3)
set(CMAKE_MODULE_PATH "E:/ChocoDoom UWP/third_party/SDL2_mixer/cmake")
project(CheckASM ASM)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/result.cmake"
  "set(CMAKE_ASM_COMPILER \"${CMAKE_ASM_COMPILER}\")\n"
  
  )