# Install script for directory: C:/Users/hi/Documents/Codex/2026-08-16/referenced-chatgpt-conversation-this-is-an/chocolate-doom/src

# Set the install prefix
if(NOT DEFINED CMAKE_INSTALL_PREFIX)
  set(CMAKE_INSTALL_PREFIX "C:/Program Files (x86)/ChocolateDoomXboxEdition")
endif()
string(REGEX REPLACE "/$" "" CMAKE_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")

# Set the install configuration name.
if(NOT DEFINED CMAKE_INSTALL_CONFIG_NAME)
  if(BUILD_TYPE)
    string(REGEX REPLACE "^[^A-Za-z0-9_]+" ""
           CMAKE_INSTALL_CONFIG_NAME "${BUILD_TYPE}")
  else()
    set(CMAKE_INSTALL_CONFIG_NAME "Debug")
  endif()
  message(STATUS "Install configuration: \"${CMAKE_INSTALL_CONFIG_NAME}\"")
endif()

# Set the component getting installed.
if(NOT CMAKE_INSTALL_COMPONENT)
  if(COMPONENT)
    message(STATUS "Install component: \"${COMPONENT}\"")
    set(CMAKE_INSTALL_COMPONENT "${COMPONENT}")
  else()
    set(CMAKE_INSTALL_COMPONENT)
  endif()
endif()

# Is this installation the result of a crosscompile?
if(NOT DEFINED CMAKE_CROSSCOMPILING)
  set(CMAKE_CROSSCOMPILING "FALSE")
endif()

if(NOT CMAKE_INSTALL_LOCAL_ONLY)
  # Include the install script for each subdirectory.
  include("C:/Users/hi/Documents/Codex/2026-08-16/referenced-chatgpt-conversation-this-is-an/build/xbox-desktop-vs/chocolate-doom/src/doom/cmake_install.cmake")
  include("C:/Users/hi/Documents/Codex/2026-08-16/referenced-chatgpt-conversation-this-is-an/build/xbox-desktop-vs/chocolate-doom/src/heretic/cmake_install.cmake")
  include("C:/Users/hi/Documents/Codex/2026-08-16/referenced-chatgpt-conversation-this-is-an/build/xbox-desktop-vs/chocolate-doom/src/hexen/cmake_install.cmake")
  include("C:/Users/hi/Documents/Codex/2026-08-16/referenced-chatgpt-conversation-this-is-an/build/xbox-desktop-vs/chocolate-doom/src/strife/cmake_install.cmake")
  include("C:/Users/hi/Documents/Codex/2026-08-16/referenced-chatgpt-conversation-this-is-an/build/xbox-desktop-vs/chocolate-doom/src/setup/cmake_install.cmake")
  include("C:/Users/hi/Documents/Codex/2026-08-16/referenced-chatgpt-conversation-this-is-an/build/xbox-desktop-vs/chocolate-doom/src/xbox/cmake_install.cmake")

endif()

string(REPLACE ";" "\n" CMAKE_INSTALL_MANIFEST_CONTENT
       "${CMAKE_INSTALL_MANIFEST_FILES}")
if(CMAKE_INSTALL_LOCAL_ONLY)
  file(WRITE "C:/Users/hi/Documents/Codex/2026-08-16/referenced-chatgpt-conversation-this-is-an/build/xbox-desktop-vs/chocolate-doom/src/install_local_manifest.txt"
     "${CMAKE_INSTALL_MANIFEST_CONTENT}")
endif()
