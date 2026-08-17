# CMake toolchain for Visual Studio's Windows Store/UWP generator.
# Invoke CMake with a Visual Studio generator and -A x64.
set(CMAKE_SYSTEM_NAME WindowsStore)
set(CMAKE_SYSTEM_VERSION 10.0.26100.0)
set(CMAKE_SYSTEM_PROCESSOR AMD64)
set(CMAKE_VS_PLATFORM_NAME x64 CACHE STRING "" FORCE)

