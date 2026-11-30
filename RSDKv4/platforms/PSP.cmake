# Plataforma PSP (pspdev / PSPSDK)
# Usada com: psp-cmake -DPLATFORM=PSP ...

add_executable(RetroEngine ${RETRO_FILES})

set_target_properties(RetroEngine PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

target_compile_options(RetroEngine PRIVATE -G0 $<$<COMPILE_LANGUAGE:CXX>:-fpermissive>)
target_compile_definitions(RetroEngine PRIVATE RETRO_PSP=1)

# --- SDL2 (porte do pspdev) ---
# No PSP o SDL2main fornece o main() real e chama SDL_main (o main do jogo).
# Precisa vir ANTES do SDL2 na linha de link.
find_package(SDL2 QUIET)
if(TARGET SDL2::SDL2main)
    target_link_libraries(RetroEngine PRIVATE SDL2::SDL2main)
else()
    target_link_libraries(RetroEngine PRIVATE SDL2main)
endif()

if(TARGET SDL2::SDL2)
    target_link_libraries(RetroEngine PRIVATE SDL2::SDL2)
elseif(TARGET SDL2::SDL2-static)
    target_link_libraries(RetroEngine PRIVATE SDL2::SDL2-static)
else()
    message(WARNING "SDL2 sem alvo CMake, linkando -lSDL2 direto")
    target_link_libraries(RetroEngine PRIVATE SDL2)
endif()

# --- Ogg / Vorbis (instalados com psp-pacman) ---
find_library(OGG_LIBRARY ogg)
find_library(VORBIS_LIBRARY vorbis)
find_library(VORBISFILE_LIBRARY vorbisfile)

if(OGG_LIBRARY AND VORBIS_LIBRARY AND VORBISFILE_LIBRARY)
    message(STATUS "Ogg/Vorbis encontrados")
    target_link_libraries(RetroEngine PRIVATE
        ${VORBISFILE_LIBRARY} ${VORBIS_LIBRARY} ${OGG_LIBRARY})
else()
    message(FATAL_ERROR "libogg/libvorbis nao encontrados. Rode: psp-pacman -S libogg libvorbis")
endif()

# --- Bibliotecas do PSPSDK ---
target_link_libraries(RetroEngine PRIVATE
    pspdebug pspdisplay pspge pspgu pspctrl pspaudio psppower psphprm m)

# --- Gera o EBOOT.PBP ---
create_pbp_file(
    TARGET RetroEngine
    ICON_PATH NULL
    BACKGROUND_PATH NULL
    PREVIEW_PATH NULL
    TITLE "Sonic 1 PSP"
)
