cmake_minimum_required(VERSION 3.16)
project(wfs_visual_preview LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(wfs_render_preview
    render_preview.cpp
    ../../main/rendering/rendering_core.cpp
)

target_include_directories(wfs_render_preview PRIVATE
    ../../main/rendering
)

if(MSVC)
    target_compile_options(wfs_render_preview PRIVATE /W4 /WX)
else()
    target_compile_options(wfs_render_preview PRIVATE
        -Wall -Wextra -Wpedantic -Werror
    )
endif()
