
cmake_minimum_required(VERSION 3.20)

project(myapp C)

# ADLX SDK liegt eine Ebene über dem Projektverzeichnis
set(ADLX_SDK "${CMAKE_CURRENT_SOURCE_DIR}/../ADLX")

add_executable(myapp
    src/main.c
    ${ADLX_SDK}/SDK/ADLXHelper/Windows/C/ADLXHelper.c
    ${ADLX_SDK}/SDK/Platform/Windows/WinAPIs.c
)

# Include-Verzeichnisse
target_include_directories(myapp PRIVATE
    ${ADLX_SDK}
    ${ADLX_SDK}/SDK/Include
    ${ADLX_SDK}/SDK/ADLXHelper/Windows/C
    ${ADLX_SDK}/SDK/Platform/Windows
)

# Compiler-Definitionen
target_compile_definitions(myapp PRIVATE
    _WIN32_WINNT=0x0601
    WIN32_LEAN_AND_MEAN
)

# Windows-Bibliotheken
target_link_libraries(myapp PRIVATE
    kernel32
    user32
    advapi32
    ole32
    oleaut32
    uuid
)
