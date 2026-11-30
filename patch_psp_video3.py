# -*- coding: utf-8 -*-
"""Terceiro ajuste: logs de memoria (PSP_MEM) em varios pontos da inicializacao.
Uso (dentro de ~/Sonic1-PSP):  python3 patch_psp_video3.py
Precisa ter rodado os patches 1 e 2 antes. Pode rodar mais de uma vez."""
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


def add_after(text, pattern, extra, label):
    m = re.search(pattern, text)
    if not m:
        print(f"  ERRO: nao achei '{label}'")
        return None
    print(f"  ok: {label}")
    return text[:m.end()] + extra + text[m.end():]


ok_all = True

print("RetroEngine.hpp")
h = load("RetroEngine.hpp")
if "PSP_MEM" in h:
    print("  ja aplicado, pulando")
elif "pspTexFmt" not in h:
    print("  ERRO: rode primeiro os patches 1 e 2")
    ok_all = False
else:
    a = re.search(r"#define PSP_DIAG\(\.\.\.\) PspLog\(__VA_ARGS__\)", h)
    b = re.search(r"#else\s*#define PSP_DIAG\(\.\.\.\)\s*#endif", h)
    if not a or not b:
        print("  ERRO: nao achei as macros PSP_DIAG")
        ok_all = False
    else:
        h = h.replace(a.group(0), a.group(0) + "\n#define PSP_MEM(label) PspMem(label)\nvoid PspMem(const char *label);", 1)
        h = re.sub(r"#else\s*#define PSP_DIAG\(\.\.\.\)\s*#endif",
                   "#else\n#define PSP_DIAG(...)\n#define PSP_MEM(label)\n#endif", h, count=1)
        print("  ok: macro PSP_MEM")
        save("RetroEngine.hpp", h)

print("Drawing.cpp")
d = load("Drawing.cpp")
if "PSP_MEM" in d:
    print("  ja aplicado, pulando")
else:
    for pat, label_name, label in [
        (r'PSP_DIAG\("SDL_CreateWindow -> %p \(%s\)", \(void \*\)Engine\.window, SDL_GetError\(\)\);', "apos janela", "memoria apos a janela"),
        (r'PSP_DIAG\("SDL_CreateRenderer -> %p \(%s\)", \(void \*\)Engine\.renderer, SDL_GetError\(\)\);', "apos renderer", "memoria apos o renderer"),
        (r'PSP_DIAG\("screenBuffer -> %p \(%s\)", \(void \*\)Engine\.screenBuffer, SDL_GetError\(\)\);', "apos screenBuffer", "memoria apos o screenBuffer"),
    ]:
        new = add_after(d, pat, f'\n    PSP_MEM("{label_name}");', label)
        if new is None:
            ok_all = False
            break
        d = new
    else:
        save("Drawing.cpp", d)

print("RetroEngine.cpp")
r = load("RetroEngine.cpp")
if "PSP_MEM" in r:
    print("  ja aplicado, pulando")
else:
    for pat, label_name, label in [
        (r'PSP_DIAG\("LoadGameConfig -> %d \(%s\)", \(int\)pspCfg, SDL_GetError\(\)\);', "apos LoadGameConfig", "memoria apos LoadGameConfig"),
        (r'PSP_DIAG\("InitRenderDevice -> %d \(%s\)", \(int\)pspRender, SDL_GetError\(\)\);', "apos InitRenderDevice", "memoria apos InitRenderDevice"),
    ]:
        new = add_after(r, pat, f'\n    PSP_MEM("{label_name}");', label)
        if new is None:
            ok_all = False
            break
        r = new
    else:
        save("RetroEngine.cpp", r)

print()
print("PRONTO." if ok_all else "ALGO FALHOU: me mande este texto.")
sys.exit(0 if ok_all else 1)
