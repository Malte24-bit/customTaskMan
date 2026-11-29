# Point at the ADLX SDK root (where SDK/ lives)
set(ADLX_SDK "C:/path/to/ADLX")

add_executable(myapp
    main.c
    ${ADLX_SDK}/SDK/ADLXHelper/Windows/C/ADLXHelper.c
    ${ADLX_SDK}/SDK/Platform/Windows/WinAPIs.c
)

target_include_directories(myapp PRIVATE
    ${ADLX_SDK}
    ${ADLX_SDK}/SDK/Include
)   