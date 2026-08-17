cmake_minimum_required(VERSION 4.0.3)
set(CMAKE_MODULE_PATH "C:/Users/hi/Documents/Codex/2026-08-16/referenced-chatgpt-conversation-this-is-an/third_party/SDL2_mixer/cmake")
project(CheckASM ASM)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/result.cmake"
  "set(CMAKE_ASM_COMPILER \"${CMAKE_ASM_COMPILER}\")\n"
  
  )