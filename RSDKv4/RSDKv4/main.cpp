#include "RetroEngine.hpp"

#include <stdarg.h>
#include <stdlib.h>

#ifdef RETRO_PSP
#include <new>
#include <errno.h>
#include <malloc.h>
#include <string.h>
#include <unistd.h>
#include <pspkernel.h>
#endif

#if !RETRO_USE_ORIGINAL_CODE

#if RETRO_PLATFORM == RETRO_WIN
#include "Windows.h"
#endif

void parseArguments(int argc, char *argv[])
{
    for (int a = 0; a < argc; ++a) {
        const char *find = "";

        find = strstr(argv[a], "stage=");
        if (find) {
            int b = 0;
            int c = 6;
            while (find[c] && find[c] != ';') Engine.startSceneFolder[b++] = find[c++];
            Engine.startSceneFolder[b] = 0;
        }

        find = strstr(argv[a], "scene=");
        if (find) {
            int b = 0;
            int c = 6;
            while (find[c] && find[c] != ';') Engine.startSceneID[b++] = find[c++];
            Engine.startSceneID[b] = 0;
        }

        find = strstr(argv[a], "console=true");
        if (find) {
            engineDebugMode       = true;
            Engine.devMenu        = true;
            Engine.consoleEnabled = true;
#if RETRO_PLATFORM == RETRO_WIN
            AllocConsole();
            freopen_s((FILE **)stdin, "CONIN$", "w", stdin);
            freopen_s((FILE **)stdout, "CONOUT$", "w", stdout);
            freopen_s((FILE **)stderr, "CONOUT$", "w", stderr);
#endif
        }

        find = strstr(argv[a], "usingCWD=true");
        if (find) {
            usingCWD = true;
        }
    }
}
#endif

#ifdef RETRO_PSP
// ---- Diagnóstico para PSP (o PSP não tem console) ----
// Grava psp_boot.log e psp_stdout.log na pasta do jogo.
void PspLog(const char *fmt, ...)
{
    FILE *f = fopen("psp_boot.log", "a");
    if (!f) return;
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fputc('\n', f);
    fclose(f);
}

static void PspSDLLog(void *userdata, int category, SDL_LogPriority priority, const char *message)
{
    PspLog("[SDL cat=%d prio=%d] %s", category, (int)priority, message);
}

// Formato de textura que o renderer do PSP aceitou (definido no Drawing.cpp)
unsigned int pspTexFmt = SDL_PIXELFORMAT_RGB565;

// Copia uma linha do frame buffer do motor (RGB565) para a textura, convertendo as cores
void PspCopyLine(ushort *dst, const ushort *src, int w)
{
    if (pspTexFmt == SDL_PIXELFORMAT_BGR565) {
        for (int x = 0; x < w; ++x) {
            ushort v = src[x];
            dst[x]   = (ushort)(((v & 0xF800) >> 11) | (v & 0x07E0) | ((v & 0x001F) << 11));
        }
    }
    else if (pspTexFmt == SDL_PIXELFORMAT_ABGR8888) {
        uint *d = (uint *)dst;
        for (int x = 0; x < w; ++x) {
            uint v = src[x];
            uint r = (v >> 11) & 0x1F;
            uint g = (v >> 5) & 0x3F;
            uint b = v & 0x1F;
            r      = (r << 3) | (r >> 2);
            g      = (g << 2) | (g >> 4);
            b      = (b << 3) | (b >> 2);
            d[x]   = 0xFF000000u | (b << 16) | (g << 8) | r;
        }
    }
    else {
        memcpy(dst, src, w * sizeof(ushort));
    }
}

static bool pspLogReady = false;

// Registra o estado da memoria neste ponto da inicializacao
void PspMem(const char *label)
{
    struct mallinfo mi = mallinfo();
    PspLog("mem[%s]: heap total=%lu KB em_uso=%lu KB livre=%lu KB | brk=%p | sistema: livre=%lu KB maior_bloco=%lu KB", label,
           (unsigned long)mi.arena / 1024, (unsigned long)mi.uordblks / 1024, (unsigned long)mi.fordblks / 1024, sbrk(0),
           (unsigned long)sceKernelTotalFreeMemSize() / 1024, (unsigned long)sceKernelMaxFreeMemSize() / 1024);

    // testa alocar (e escrever) blocos de varios tamanhos
    unsigned long sizes[] = { 128, 256, 512, 1024, 2048, 4096, 8192, 16384 };
    char line[160];
    int len = 0;
    for (int i = 0; i < 8; ++i) {
        void *p = malloc(sizes[i] * 1024);
        if (p) {
            memset(p, 0xA5, sizes[i] * 1024);
            free(p);
        }
        len += snprintf(line + len, sizeof(line) - len, "%luK:%s ", sizes[i], p ? "ok" : "X");
    }
    PspLog("  teste de malloc: %s", line);
}

// Quando uma alocacao falha, tenta de outras formas e registra o que funcionou
static void *PspAllocRetry(size_t n, const char *tag, int err)
{
    PspLog("  [%s] alocacao de %lu bytes falhou (errno=%d). Tentando alternativas:", tag, (unsigned long)n, err);
    void *p = malloc(n);
    PspLog("    de novo malloc(n) -> %p", p);
    if (p) return p;
    size_t r = (n + 0xFFFF) & ~(size_t)0xFFFF;
    p        = malloc(r);
    PspLog("    malloc(arredondado para 64K = %lu) -> %p", (unsigned long)r, p);
    if (p) return p;
    p = memalign(64, n);
    PspLog("    memalign(64, n) -> %p", p);
    if (p) return p;
    p = calloc(1, n);
    PspLog("    calloc(1, n) -> %p", p);
    return p;
}

// Alocacoes grandes do motor (new) aparecem no log; falhas tambem
void *operator new(size_t n)
{
    void *p = malloc(n);
    int err = errno;
    if (pspLogReady && (n >= 128 * 1024 || !p)) PspLog("new(%lu KB) -> %s", (unsigned long)(n / 1024), p ? "ok" : "FALHOU");
    if (!p && pspLogReady) {
        p = PspAllocRetry(n, "new", err);
        if (!p) PspMem("falha de new");
    }
    if (!p) throw std::bad_alloc();
    return p;
}
void *operator new[](size_t n)
{
    void *p = malloc(n);
    int err = errno;
    if (pspLogReady && (n >= 128 * 1024 || !p)) PspLog("new[](%lu KB) -> %s", (unsigned long)(n / 1024), p ? "ok" : "FALHOU");
    if (!p && pspLogReady) {
        p = PspAllocRetry(n, "new[]", err);
        if (!p) PspMem("falha de new[]");
    }
    if (!p) throw std::bad_alloc();
    return p;
}
void operator delete(void *p) noexcept { free(p); }
void operator delete[](void *p) noexcept { free(p); }
void operator delete(void *p, size_t) noexcept { free(p); }
void operator delete[](void *p, size_t) noexcept { free(p); }

// Alocacoes grandes feitas pelo SDL
static SDL_malloc_func pspOrigMalloc;
static SDL_calloc_func pspOrigCalloc;
static SDL_realloc_func pspOrigRealloc;
static SDL_free_func pspOrigFree;

static void *PspSDLMalloc(size_t n)
{
    void *p = pspOrigMalloc(n);
    int err = errno;
    if (pspLogReady && (n >= 128 * 1024 || !p)) PspLog("SDL malloc(%lu KB) -> %s", (unsigned long)(n / 1024), p ? "ok" : "FALHOU");
    if (!p && pspLogReady) p = PspAllocRetry(n, "SDL malloc", err);
    return p;
}
static void *PspSDLCalloc(size_t a, size_t b)
{
    void *p = pspOrigCalloc(a, b);
    int err = errno;
    if (pspLogReady && (a * b >= 128 * 1024 || !p)) PspLog("SDL calloc(%lu KB) -> %s", (unsigned long)(a * b / 1024), p ? "ok" : "FALHOU");
    if (!p && pspLogReady) {
        p = PspAllocRetry(a * b, "SDL calloc", err);
        if (p) memset(p, 0, a * b);
    }
    return p;
}
static void *PspSDLRealloc(void *q, size_t n)
{
    void *p = pspOrigRealloc(q, n);
    if (pspLogReady && (n >= 128 * 1024 || !p)) PspLog("SDL realloc(%lu KB) -> %s", (unsigned long)(n / 1024), p ? "ok" : "FALHOU");
    return p;
}
static void PspSDLFree(void *p) { pspOrigFree(p); }

static void PspHeapProbe()
{
    unsigned long sizes[] = { 1024, 4096, 8192, 16384 };
    for (int i = 0; i < 4; ++i) {
        void *p = malloc(sizes[i] * 1024);
        PspLog("heap: malloc(%lu KB) -> %s", sizes[i], p ? "ok" : "FALHOU");
        if (p) free(p);
    }
}
#endif

int main(int argc, char *argv[])
{
#ifdef RETRO_PSP
    remove("psp_boot.log");
    freopen("psp_stdout.log", "w", stdout);
    setvbuf(stdout, NULL, _IONBF, 0);
    SDL_LogSetOutputFunction(PspSDLLog, NULL);
    engineDebugMode = true;
    PspLog("main: inicio (argc=%d)", argc);
    PspHeapProbe();
    SDL_GetMemoryFunctions(&pspOrigMalloc, &pspOrigCalloc, &pspOrigRealloc, &pspOrigFree);
    SDL_SetMemoryFunctions(PspSDLMalloc, PspSDLCalloc, PspSDLRealloc, PspSDLFree);
    pspLogReady = true;
    PspMem("main inicio");
#endif

#if !RETRO_USE_ORIGINAL_CODE
    parseArguments(argc, argv);
#endif

    SDL_SetHint(SDL_HINT_WINRT_HANDLE_BACK_BUTTON, "1");

#ifdef RETRO_PSP
    PspLog("main: chamando Engine.Init()");
#endif
    Engine.Init();
#ifdef RETRO_PSP
    PspLog("main: Init() voltou. running=%d gameMode=%d usingDataFile=%d", (int)Engine.running, (int)Engine.gameMode,
           (int)Engine.usingDataFile);
    PspLog("main: SDL_GetError='%s'", SDL_GetError());
    PspLog("main: chamando Engine.Run()");
#endif
    Engine.Run();
#ifdef RETRO_PSP
    PspLog("main: Run() voltou. SDL_GetError='%s'", SDL_GetError());
#endif

#if !RETRO_USE_ORIGINAL_CODE
    if (Engine.consoleEnabled) {
#if RETRO_PLATFORM == RETRO_WIN
        FreeConsole();
#endif
    }
#endif

    return 0;
}

#if RETRO_PLATFORM == RETRO_UWP
int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) { return SDL_WinRTRunApp(main, NULL); }
#endif
