cmake_minimum_required(VERSION 3.21)

project(ChocolateDoomXboxEdition LANGUAGES C CXX)

option(XBOX_UWP "Build the Xbox Dev Mode Windows Store/UWP target" OFF)
option(XBOX_PORT "Build the Chocolate Doom Xbox Edition target" ON)

# SDL2 is built from pinned source so the Xbox project does not depend on a
# machine-wide SDL installation. The UWP build uses SDL's WinRT backends and
# static linking, which keeps the package self-contained.
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL2_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
if(XBOX_UWP)
    set(WINDOWS_STORE ON CACHE BOOL "" FORCE)
    set(SDL2_DISABLE_SDL2MAIN ON CACHE BOOL "" FORCE)
endif()

add_subdirectory(third_party/SDL2 third_party/SDL2-build EXCLUDE_FROM_ALL)

# SDL is a separate static-library target.  Propagate the Xbox platform
# define to SDL itself so its WinRT sources select the Xbox-specific paths.
if(XBOX_UWP AND TARGET SDL2-static)
    target_compile_definitions(SDL2-static PRIVATE XBOX_UWP=1)
endif()

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_VENDORED ON CACHE BOOL "" FORCE)
set(SDL2MIXER_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_CMD OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_FLAC_LIBFLAC OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_FLAC_DRFLAC ON CACHE BOOL "" FORCE)
set(SDL2MIXER_MIDI_FLUIDSYNTH OFF CACHE BOOL "" FORCE)
if(XBOX_UWP)
  set(SDL2MIXER_MIDI_NATIVE OFF CACHE BOOL "" FORCE)
endif()
add_subdirectory(third_party/SDL2_mixer third_party/SDL2_mixer-build EXCLUDE_FROM_ALL)
if(TARGET SDL2_mixer::SDL2_mixer-static AND NOT TARGET SDL2_mixer::SDL2_mixer)
    add_library(SDL2_mixer::SDL2_mixer ALIAS SDL2_mixer)
endif()

set(SDL2NET_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL2NET_SAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/SDL2_net third_party/SDL2_net-build EXCLUDE_FROM_ALL)
if(TARGET SDL2_net::SDL2_net-static AND NOT TARGET SDL2_net::SDL2_net)
    add_library(SDL2_net::SDL2_net ALIAS SDL2_net)
endif()

add_subdirectory(chocolate-doom)
