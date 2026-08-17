set(XBOX_SOURCE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")

set(XBOX_ENGINE_SOURCES)
foreach(source IN LISTS SOURCE_FILES_WITH_DEH)
    if(NOT source STREQUAL "i_main.c")
        if(XBOX_UWP AND source STREQUAL "i_winmusic.c")
            continue()
        endif()
        list(APPEND XBOX_ENGINE_SOURCES "${CMAKE_SOURCE_DIR}/chocolate-doom/src/${source}")
    endif()
endforeach()

set(XBOX_APP_SOURCES
    "${XBOX_SOURCE_ROOT}/xbox_main.c"
    "${XBOX_SOURCE_ROOT}/xbox_launcher.cpp"
    "${XBOX_SOURCE_ROOT}/xbox_storage.cpp"
    "${XBOX_SOURCE_ROOT}/xbox_logging.cpp"
    "${XBOX_SOURCE_ROOT}/xbox_font.c"
    "${XBOX_SOURCE_ROOT}/xbox_font.h"
    "${XBOX_SOURCE_ROOT}/xbox_storage.h"
    "${XBOX_SOURCE_ROOT}/xbox_logging.h")

if(XBOX_UWP)
    list(APPEND XBOX_APP_SOURCES
         "${XBOX_SOURCE_ROOT}/xbox_uwp_entry.cpp")
    add_executable(ChocolateDoomXbox WIN32 ${XBOX_ENGINE_SOURCES} ${XBOX_APP_SOURCES})
else()
    add_executable(ChocolateDoomXbox ${XBOX_ENGINE_SOURCES} ${XBOX_APP_SOURCES})
endif()

target_include_directories(ChocolateDoomXbox PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}/../../"
    "${CMAKE_SOURCE_DIR}/chocolate-doom/src"
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_SOURCE_DIR}/chocolate-doom/textscreen"
    "${CMAKE_SOURCE_DIR}/chocolate-doom/opl"
    "${CMAKE_SOURCE_DIR}/chocolate-doom/pcsound"
    "${CMAKE_SOURCE_DIR}/chocolate-doom/win32"
    "${CMAKE_SOURCE_DIR}/third_party/SDL2/include")
target_compile_features(ChocolateDoomXbox PRIVATE c_std_99 cxx_std_17)
target_compile_definitions(ChocolateDoomXbox PRIVATE XBOX_PORT=1)
if(XBOX_UWP)
    target_compile_definitions(ChocolateDoomXbox PRIVATE
        XBOX_UWP=1
        SDL_WINRT_METADATA_FILE_AVAILABLE=1
        __WINRT__=1)
    target_compile_definitions(ChocolateDoomXbox PRIVATE _SILENCE_EXPERIMENTAL_COROUTINE_DEPRECATION_WARNINGS=1)
    target_compile_options(ChocolateDoomXbox PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/ZW>")
endif()
target_link_libraries(ChocolateDoomXbox PRIVATE doom ${EXTRA_LIBS})
set_target_properties(ChocolateDoomXbox PROPERTIES OUTPUT_NAME "ChocolateDoomXbox")
if(XBOX_UWP)
    target_link_libraries(ChocolateDoomXbox PRIVATE windowsapp runtimeobject)
endif()
