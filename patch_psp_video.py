# -*- coding: utf-8 -*-
"""Aplica os ajustes de video/diagnostico do PSP no codigo do RSDKv4.
Uso (dentro de ~/Sonic1-PSP):  python3 patch_psp_video.py
Pode rodar mais de uma vez: se ja foi aplicado, ele avisa e pula."""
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
    found = re.findall(pattern, text, flags)
    if len(found) < 1:
        print(f"  ERRO: nao achei o trecho '{label}'")
        return None
    new = re.sub(pattern, repl, text, count=1, flags=flags)
    print(f"  ok: {label}")
    return new


ok_all = True

# ------------------------------------------------------------ Drawing.cpp
print("Drawing.cpp")
d = load("Drawing.cpp")
if "RETRO_PSP" in d:
    print("  ja aplicado, pulando")
else:
    steps = [
        # janela fixa em 480x272, sem escala 2x e sem modo HQ
        (r"(?P<i>[ \t]*)(?P<s>Engine\.window\s*=\s*SDL_CreateWindow\(gameTitle,.*?flags\);)",
         lambda m: ("#ifdef RETRO_PSP\n"
                    f"{m.group('i')}Engine.windowScale = 1;\n"
                    f"{m.group('i')}Engine.useHQModes  = false;\n"
                    f"{m.group('i')}Engine.window = SDL_CreateWindow(gameTitle, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 480, 272, flags);\n"
                    f"{m.group('i')}PSP_DIAG(\"SDL_CreateWindow -> %p (%s)\", (void *)Engine.window, SDL_GetError());\n"
                    "#else\n"
                    f"{m.group('i')}{m.group('s')}\n"
                    "#endif"),
         "janela 480x272"),
        # log depois de criar o renderer
        (r"(?P<i>[ \t]*)(?P<s>Engine\.renderer\s*=\s*SDL_CreateRenderer\(Engine\.window,\s*-1,\s*SDL_RENDERER_ACCELERATED\);)",
         lambda m: (f"{m.group('i')}{m.group('s')}\n"
                    "#ifdef RETRO_PSP\n"
                    f"{m.group('i')}PSP_DIAG(\"SDL_CreateRenderer -> %p (%s)\", (void *)Engine.renderer, SDL_GetError());\n"
                    "#endif"),
         "log do renderer"),
        # log depois de criar o buffer de tela normal
        (r"(?P<i>[ \t]*)if \(!Engine\.screenBuffer\) \{",
         lambda m: ("#ifdef RETRO_PSP\n"
                    f"{m.group('i')}PSP_DIAG(\"screenBuffer -> %p (%s)\", (void *)Engine.screenBuffer, SDL_GetError());\n"
                    "#endif\n"
                    f"{m.group('i')}if (!Engine.screenBuffer) {{"),
         "log do screenBuffer"),
        # nao cria o buffer 2x (HQ) no PSP
        (r"(?P<i>[ \t]*)(?P<s>Engine\.screenBuffer2x\s*=\s*SDL_CreateTexture\(.*?return 0;\s*\})",
         lambda m: ("#ifndef RETRO_PSP\n"
                    f"{m.group('i')}{m.group('s')}\n"
                    "#endif"),
         "sem buffer 2x"),
    ]
    for pat, repl, label in steps:
        new = sub_one(d, pat, repl, label)
        if new is None:
            ok_all = False
            break
        d = new
    else:
        save("Drawing.cpp", d)

# ---------------------------------------------------------- RetroEngine.cpp
print("RetroEngine.cpp")
r = load("RetroEngine.cpp")
if "RETRO_PSP" in r:
    print("  ja aplicado, pulando")
else:
    pat = (r"(?P<i>[ \t]*)(?P<s>if \(LoadGameConfig\(\"Data/Game/GameConfig\.bin\"\)\) \{\s*"
           r"if \(InitRenderDevice\(\)\) \{\s*if \(InitAudioPlayback\(\)\) \{)")
    repl = lambda m: ("#ifdef RETRO_PSP\n"
                      "    bool pspCfg    = LoadGameConfig(\"Data/Game/GameConfig.bin\");\n"
                      "    PSP_DIAG(\"LoadGameConfig -> %d (%s)\", (int)pspCfg, SDL_GetError());\n"
                      "    bool pspRender = pspCfg && InitRenderDevice();\n"
                      "    PSP_DIAG(\"InitRenderDevice -> %d (%s)\", (int)pspRender, SDL_GetError());\n"
                      "    bool pspAudio  = pspRender && InitAudioPlayback();\n"
                      "    PSP_DIAG(\"InitAudioPlayback -> %d (%s)\", (int)pspAudio, SDL_GetError());\n"
                      "    if (pspCfg) {\n"
                      "        if (pspRender) {\n"
                      "            if (pspAudio) {\n"
                      "#else\n"
                      f"{m.group('i')}{m.group('s')}\n"
                      "#endif")
    new = sub_one(r, pat, repl, "logs do Init (config / video / audio)")
    if new is None:
        ok_all = False
    else:
        save("RetroEngine.cpp", new)

# ---------------------------------------------------------- RetroEngine.hpp
print("RetroEngine.hpp")
h = load("RetroEngine.hpp")
if "PSP_DIAG" in h:
    print("  ja aplicado, pulando")
else:
    new = sub_one(
        h, r"extern RetroEngine Engine;",
        lambda m: ("extern RetroEngine Engine;\n\n"
                   "#ifdef RETRO_PSP\n"
                   "void PspLog(const char *fmt, ...);\n"
                   "#define PSP_DIAG(...) PspLog(__VA_ARGS__)\n"
                   "#else\n"
                   "#define PSP_DIAG(...)\n"
                   "#endif"),
        "macro PSP_DIAG")
    if new is None:
        ok_all = False
    else:
        save("RetroEngine.hpp", new)

print()
print("PRONTO." if ok_all else "ALGO FALHOU: me mande este texto.")
sys.exit(0 if ok_all else 1)
