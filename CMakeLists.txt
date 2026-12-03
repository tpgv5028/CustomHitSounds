# Written by "qpm restore"
include(qpm_defines.cmake)

cmake_minimum_required(VERSION 3.22)
project(${COMPILE_ID})

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED 26)
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

add_link_options(-Wl,--exclude-libs,ALL)
add_compile_options(-frtti -fPIE -fPIC -fexceptions -fdeclspec -fvisibility=hidden -O3 -Wno-c23-extensions -Wno-vla-cxx-extension)
add_compile_definitions(VERSION="${MOD_VERSION}" MOD_ID="${MOD_ID}")

string(LENGTH "${CMAKE_CURRENT_SOURCE_DIR}/" FOLDER_LENGTH)
add_compile_definitions(PAPER_ROOT_FOLDER_LENGTH=${FOLDER_LENGTH})

RECURSE_FILES(cpp_file_list ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
add_library(${COMPILE_ID} SHARED ${cpp_file_list})
target_include_directories(${COMPILE_ID} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(${COMPILE_ID} PRIVATE -llog)

include(extern.cmake)
