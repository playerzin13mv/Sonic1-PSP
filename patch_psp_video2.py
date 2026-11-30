# -*- coding: utf-8 -*-
"""Segundo ajuste de video do PSP: testa formatos de textura e converte as cores.
Uso (dentro de ~/Sonic1-PSP):  python3 patch_psp_video2.py
Precisa ter rodado o patch_psp_video.py antes. Pode rodar mais de uma vez."""
import os
import re
import sys

ROOT = sys.argv[1] if len(sys.argv) > 1 else "RSDKv4/RSDKv4"


def load(name):
    with open(os.path.join(ROOT, name), encoding="latin-1", newline="") as f:
        return f.read()


def save(name, text):
    with open(os.path.join(ROOT, name), "w", encoding="latin-1", newline="") as f:
        f.write(text)


def sub_one(text, pattern, repl, label, flags=re.S):
    if not re.search(pattern, text, flags):
        print(f"  ERRO: nao achei o trecho '{label}'")
        return None
    print(f"  ok: {label}")
    return re.sub(pattern, repl, text, count=1, flags=flags)


ok_all = True

# ------------------------------------------------------------ Drawing.cpp
print("Drawing.cpp")
d = load("Drawing.cpp")
if "pspTexFmt" in d:
    print("  ja aplicado, pulando")
elif "PSP_DIAG" not in d:
    print("  ERRO: rode primeiro o patch_psp_video.py")
    ok_all = False
else:
    create_pat = (r"(?P<i>[ \t]*)(?P<s>Engine\.screenBuffer\s*=\s*SDL_CreateTexture\(Engine\.renderer,\s*"
                  r"SDL_PIXELFORMAT_RGB565,\s*SDL_TEXTUREACCESS_STREAMING,\s*SCREEN_XSIZE,\s*SCREEN_YSIZE\);)")

    def create_repl(m):
        i = m.group("i")
        return (
            "#ifdef RETRO_PSP\n"
            f"{i}{{\n"
            f"{i}    SDL_RendererInfo pspInfo;\n"
            f"{i}    if (SDL_GetRendererInfo(Engine.renderer, &pspInfo) == 0) {{\n"
            f"{i}        PSP_DIAG(\"renderer '%s' max_tex=%dx%d formatos=%d\", pspInfo.name, pspInfo.max_texture_width, pspInfo.max_texture_height, (int)pspInfo.num_texture_formats);\n"
            f"{i}        for (Uint32 pf = 0; pf < pspInfo.num_texture_formats; ++pf)\n"
            f"{i}            PSP_DIAG(\"  formato[%d] = %s\", (int)pf, SDL_GetPixelFormatName(pspInfo.texture_formats[pf]));\n"
            f"{i}    }}\n"
            f"{i}    void *pspProbe = SDL_calloc(1, 512 * 1024);\n"
            f"{i}    PSP_DIAG(\"calloc(512KB) = %p\", pspProbe);\n"
            f"{i}    SDL_free(pspProbe);\n"
            f"{i}    unsigned int pspTries[3] = {{ SDL_PIXELFORMAT_BGR565, SDL_PIXELFORMAT_ABGR8888, SDL_PIXELFORMAT_RGB565 }};\n"
            f"{i}    Engine.screenBuffer      = NULL;\n"
            f"{i}    for (int pt = 0; pt < 3 && !Engine.screenBuffer; ++pt) {{\n"
            f"{i}        SDL_ClearError();\n"
            f"{i}        Engine.screenBuffer = SDL_CreateTexture(Engine.renderer, pspTries[pt], SDL_TEXTUREACCESS_STREAMING, SCREEN_XSIZE, SCREEN_YSIZE);\n"
            f"{i}        PSP_DIAG(\"CreateTexture(%s) -> %p (%s)\", SDL_GetPixelFormatName(pspTries[pt]), (void *)Engine.screenBuffer, SDL_GetError());\n"
            f"{i}        if (Engine.screenBuffer)\n"
            f"{i}            pspTexFmt = pspTries[pt];\n"
            f"{i}    }}\n"
            f"{i}}}\n"
            "#else\n"
            f"{i}{m.group('s')}\n"
            "#endif")

    flip_pat = r"(?P<i>[ \t]*)(?P<s>memcpy\(pixels,\s*frameBufferPtr,\s*SCREEN_XSIZE\s*\*\s*sizeof\(ushort\)\);)"

    def flip_repl(m):
        i = m.group("i")
        return ("#ifdef RETRO_PSP\n"
                f"{i}PspCopyLine(pixels, frameBufferPtr, SCREEN_XSIZE);\n"
                "#else\n"
                f"{i}{m.group('s')}\n"
                "#endif")

    for pat, repl, label in [(create_pat, create_repl, "testa formatos de textura"),
                             (flip_pat, flip_repl, "converte cores ao copiar a tela")]:
        new = sub_one(d, pat, repl, label)
        if new is None:
            ok_all = False
            break
        d = new
    else:
        save("Drawing.cpp", d)

# --------------------------------------------------------------- Debug.cpp
print("Debug.cpp")
g = load("Debug.cpp")
if "PspLog" in g:
    print("  ja aplicado, pulando")
else:
    new = sub_one(
        g, r"void PrintLog\(const char \*msg, \.\.\.\)\s*\{",
        lambda m: (m.group(0) + "\n"
                   "#ifdef RETRO_PSP\n"
                   "    {\n"
                   "        char pspBuf[0x100];\n"
                   "        va_list pspArgs;\n"
                   "        va_start(pspArgs, msg);\n"
                   "        vsnprintf(pspBuf, sizeof(pspBuf), msg, pspArgs);\n"
                   "        va_end(pspArgs);\n"
                   "        PspLog(\"[PrintLog] %s\", pspBuf);\n"
                   "    }\n"
                   "#endif"),
        "PrintLog tambem grava no psp_boot.log")
    if new is None:
        ok_all = False
    else:
        save("Debug.cpp", new)

# ---------------------------------------------------------- RetroEngine.hpp
print("RetroEngine.hpp")
h = load("RetroEngine.hpp")
if "pspTexFmt" in h:
    print("  ja aplicado, pulando")
elif "PSP_DIAG" not in h:
    print("  ERRO: rode primeiro o patch_psp_video.py")
    ok_all = False
else:
    new = sub_one(
        h, r"void PspLog\(const char \*fmt, \.\.\.\);",
        lambda m: (m.group(0) + "\n"
                   "extern unsigned int pspTexFmt;\n"
                   "void PspCopyLine(ushort *dst, const ushort *src, int w);"),
        "declaracoes pspTexFmt / PspCopyLine")
    if new is None:
        ok_all = False
    else:
        save("RetroEngine.hpp", new)

print()
print("PRONTO." if ok_all else "ALGO FALHOU: me mande este texto.")
sys.exit(0 if ok_all else 1)
