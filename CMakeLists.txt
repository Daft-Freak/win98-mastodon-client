cmake_minimum_required(VERSION 3.13.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_EXTENSIONS OFF)

project(win98test)

add_subdirectory(https)

# json parsing
include(FetchContent)
FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz)
FetchContent_MakeAvailable(json)

add_executable(win98test WIN32
    app.cpp
    html_parser.cpp
    image_loader.cpp
    main_window.cpp
    main.cpp
    mastodon_api.cpp
    post_dialog.cpp
    resource.rc
    status_control.cpp
    timestamp.cpp
)

target_compile_definitions(win98test PRIVATE WIN32_LEAN_AND_MEAN)
target_link_libraries(win98test PRIVATE
    https

    nlohmann_json::nlohmann_json

    msxml2
    shlwapi
    wininet
)