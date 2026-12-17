cmake_minimum_required(VERSION 3.20)
project(SkyrimCPP LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Статическая линковка рантайма MSVC для запуска .exe на любом ПК без DLL
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(FetchContent)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(raylib)

add_executable(SkyrimCPP
    src/main.cpp
    src/shaders.h
    src/types.h
    src/world.h
)

target_link_libraries(SkyrimCPP PRIVATE raylib)

if(MSVC)
    target_compile_options(SkyrimCPP PRIVATE /utf-8 /O2)
    # Убираем консольное окно в Release-сборке
    set_target_properties(SkyrimCPP PROPERTIES
        LINK_FLAGS_RELEASE "/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup"
    )
endif()
