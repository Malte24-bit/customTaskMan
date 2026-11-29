cmake_minimum_required(VERSION 3.20)
project(myapp C)

set(ADLX_SDK "C:/Users/maosw/OneDrive/Dokumente/Programmieren/Taskmanager-Projekt/ADLX")

add_executable(myapp
    src/main.c
    ${ADLX_SDK}/SDK/ADLXHelper/Windows/C/ADLXHelper.c
    ${ADLX_SDK}/SDK/Platform/Windows/WinAPIs.c
)

target_include_directories(myapp PRIVATE
    ${ADLX_SDK}
    ${ADLX_SDK}/SDK/Include
)

target_compile_definitions(myapp PRIVATE
    _WIN32_WINNT=0x0601
    WIN32_LEAN_AND_MEAN
)

target_link_libraries(myapp PRIVATE
    kernel32
    user32
    advapi32
    ole32
    oleaut32
    uuid
)   