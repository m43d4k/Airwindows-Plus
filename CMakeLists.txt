cmake_minimum_required(VERSION 3.25)
set(CMAKE_OSX_ARCHITECTURES arm64)
project(WarfAirwindows LANGUAGES C CXX)
if(NOT APPLE)
    message(FATAL_ERROR "Warf plug-ins currently target macOS on Apple Silicon")
endif()

include(FetchContent)
find_package(Git REQUIRED)

# Populate in place so configuring never needs to delete a dependency directory.
function(warf_dependency name repository revision)
    FetchContent_Declare(${name}
        DOWNLOAD_COMMAND "${GIT_EXECUTABLE}" init -q <SOURCE_DIR>
        COMMAND "${GIT_EXECUTABLE}" -C <SOURCE_DIR> fetch --depth=1
            "https://github.com/${repository}.git" "${revision}"
        COMMAND "${GIT_EXECUTABLE}" -C <SOURCE_DIR> checkout --detach FETCH_HEAD
        COMMAND "${GIT_EXECUTABLE}" -C <SOURCE_DIR> submodule update --init --recursive)
endfunction()

warf_dependency(juce juce-framework/JUCE 8.0.12)
warf_dependency(clapext free-audio/clap-juce-extensions cacbc07d54a86f35c2c4430ab37cdb57b6b746da)
FetchContent_MakeAvailable(juce clapext)

include(CTest)
include(cmake/WarfPlugin.cmake)
add_subdirectory(plugins/ClipOnly2)
