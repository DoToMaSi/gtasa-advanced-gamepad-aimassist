cmake_minimum_required(VERSION 3.16)
project(CoDAimSA LANGUAGES CXX)

if(NOT DEFINED ENV{PLUGIN_SDK_DIR})
    message(FATAL_ERROR "PLUGIN_SDK_DIR environment variable is not set")
endif()

set(PLUGIN_SDK_DIR "$ENV{PLUGIN_SDK_DIR}" CACHE PATH "Plugin-SDK root")

add_library(CoDAimSA SHARED
    src/Main.cpp
    src/Config.cpp
    src/InputMath.cpp
    src/AimAssist.cpp
    src/AimSensibility.cpp
    src/Logger.cpp
)

target_include_directories(CoDAimSA PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${PLUGIN_SDK_DIR}/plugin_sa
    ${PLUGIN_SDK_DIR}/plugin_sa/game_sa
    ${PLUGIN_SDK_DIR}/plugin_sa/game_sa/enums
    ${PLUGIN_SDK_DIR}/plugin_sa/game_sa/rw
    ${PLUGIN_SDK_DIR}/shared
    ${PLUGIN_SDK_DIR}/shared/game
    ${PLUGIN_SDK_DIR}/shared/extensions
    ${PLUGIN_SDK_DIR}/shared/dxsdk
    ${PLUGIN_SDK_DIR}/injector
)

target_compile_definitions(CoDAimSA PRIVATE
    _CRT_SECURE_NO_WARNINGS
    _CRT_NON_CONFORMING_SWPRINTFS
    GTASA
    GTAGAME_NAME="San Andreas"
    GTAGAME_ABBR="SA"
    GTAGAME_ABBRLOW="sa"
    GTAGAME_PROTAGONISTNAME="CJ"
    GTAGAME_CITYNAME="San Andreas"
    _DX9_SDK_INSTALLED
    PLUGIN_SGV_10US
    RW
    GINPUT_COMPILE_SA_VERSION
    "TARGET_NAME=R\"(CoDAimSA)\""
)

if(MSVC)
    target_compile_options(CoDAimSA PRIVATE /W3 /sdl- /std:c++latest)
    set_property(TARGET CoDAimSA PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    set_property(TARGET CoDAimSA PROPERTY CXX_STANDARD 23)
endif()

target_link_directories(CoDAimSA PRIVATE
    ${PLUGIN_SDK_DIR}/output/lib
    ${PLUGIN_SDK_DIR}/shared/dxsdk
)

target_link_libraries(CoDAimSA PRIVATE
    Plugin.lib
    d3d9.lib
    d3dx9.lib
)

set_target_properties(CoDAimSA PROPERTIES
    PREFIX ""
    SUFFIX ".asi"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_CURRENT_SOURCE_DIR}/../../"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_CURRENT_SOURCE_DIR}/../../"
    LIBRARY_OUTPUT_DIRECTORY_RELEASE "${CMAKE_CURRENT_SOURCE_DIR}/../../"
    LIBRARY_OUTPUT_DIRECTORY_DEBUG "${CMAKE_CURRENT_SOURCE_DIR}/../../"
)

# Only seed the deployed INI if missing — never clobber player tweaks.
add_custom_command(TARGET CoDAimSA POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/CoDAimSA.ini"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../CoDAimSA.ini.example"
    COMMAND ${CMAKE_COMMAND}
        -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/CoDAimSA.ini
        -DDST=${CMAKE_CURRENT_SOURCE_DIR}/../../CoDAimSA.ini
        -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/CopyIniIfMissing.cmake
    COMMENT "Seed CoDAimSA.ini if missing; always refresh .example"
)
