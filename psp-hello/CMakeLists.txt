cmake_minimum_required(VERSION 3.5)
project(hello_psp C)

add_executable(hello main.c)
target_link_libraries(hello PRIVATE pspdebug pspdisplay pspge)

create_pbp_file(
    TARGET hello
    ICON_PATH NULL
    BACKGROUND_PATH NULL
    PREVIEW_PATH NULL
    TITLE "Sonic 1 PSP - Hello"
)
