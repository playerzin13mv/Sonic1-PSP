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

// ---- Arena propria para alocacoes grandes ----
// O malloc do PSP falha de forma estranha depois que o renderer e criado.
// Reservamos um bloco grande logo no inicio (quando o malloc funciona) e
// distribuimos as alocacoes grandes a partir dele.
struct alignas(64) PspBlk {
    size_t size;
    PspBlk *prev;
    PspBlk *next;
    int isFree;
};

static unsigned char *pspArena = NULL;
static size_t pspArenaSize     = 0;
static PspBlk *pspArenaHead    = NULL;
static size_t pspArenaUsed     = 0;
static size_t pspArenaPeak     = 0;
static const size_t PSP_ARENA_MIN = 16 * 1024; // a partir disso usa a arena

static inline bool PspInArena(void *p) { return pspArena && (unsigned char *)p >= pspArena && (unsigned char *)p < pspArena + pspArenaSize; }

static void *PspArenaAlloc(size_t n)
{
    if (!pspArena) return NULL;
    n = (n + 63) & ~(size_t)63;
    for (PspBlk *b = pspArenaHead; b; b = b->next) {
        if (b->isFree && b->size >= n) {
            if (b->size >= n + sizeof(PspBlk) + 64) {
                PspBlk *r = (PspBlk *)((unsigned char *)b + sizeof(PspBlk) + n);
                r->size   = b->size - n - sizeof(PspBlk);
                r->prev   = b;
                r->next   = b->next;
                r->isFree = 1;
                if (b->next) b->next->prev = r;
                b->next = r;
                b->size = n;
            }
            b->isFree = 0;
            pspArenaUsed += b->size;
            if (pspArenaUsed > pspArenaPeak) pspArenaPeak = pspArenaUsed;
            return (unsigned char *)b + sizeof(PspBlk);
        }
    }
    return NULL;
}

static void PspArenaFree(void *p)
{
    PspBlk *b = (PspBlk *)((unsigned char *)p - sizeof(PspBlk));
    if (b->isFree) return;
    pspArenaUsed -= b->size;
    b->isFree = 1;
    if (b->next && b->next->isFree) {
        b->size += sizeof(PspBlk) + b->next->size;
        b->next = b->next->next;
        if (b->next) b->next->prev = b;
    }
    if (b->prev && b->prev->isFree) {
        PspBlk *a = b->prev;
        a->size += sizeof(PspBlk) + b->size;
        a->next = b->next;
        if (a->next) a->next->prev = a;
    }
}

static void *PspArenaRealloc(void *q, size_t n)
{
    PspBlk *b = (PspBlk *)((unsigned char *)q - sizeof(PspBlk));
    if (n <= b->size) return q;
    void *p = PspArenaAlloc(n);
    if (!p) return NULL;
    memcpy(p, q, b->size);
    PspArenaFree(q);
    return p;
}

// Registra o estado da memoria neste ponto da inicializacao
void PspMem(const char *label)
{
    struct mallinfo mi = mallinfo();
    PspLog("mem[%s]: heap total=%lu KB em_uso=%lu KB livre=%lu KB | brk=%p | sistema: livre=%lu KB maior_bloco=%lu KB", label,
           (unsigned long)mi.arena / 1024, (unsigned long)mi.uordblks / 1024, (unsigned long)mi.fordblks / 1024, sbrk(0),
           (unsigned long)sceKernelTotalFreeMemSize() / 1024, (unsigned long)sceKernelMaxFreeMemSize() / 1024);

    if (pspArena)
        PspLog("  arena: usado=%lu KB pico=%lu KB de %lu KB", (unsigned long)pspArenaUsed / 1024, (unsigned long)pspArenaPeak / 1024,
               (unsigned long)pspArenaSize / 1024);

    // testa alocar (e escrever) blocos de varios tamanhos
    unsigned long sizes[] = { 128, 256, 512, 1024, 2048, 4096, 8192, 16384 };
    char line[160];
    int len = 0;
    for (int i = 0; i < 8; ++i) {
        void *volatile p = malloc(sizes[i] * 1024);
        if (p) {
            memset(p, 0xA5, sizes[i] * 1024);
            free(p);
        }
        len += snprintf(line + len, sizeof(line) - len, "%luK:%s ", sizes[i], p ? "ok" : "X");
    }
    PspLog("  teste de malloc: %s", line);
}

// Reserva a arena no inicio (tenta tamanhos decrescentes)
static void PspArenaInit()
{
    size_t sizesMB[] = { 16, 12, 8, 4 };
    for (int i = 0; i < 4; ++i) {
        size_t sz = sizesMB[i] * 1024 * 1024;
        void *p   = memalign(64, sz);
        PspLog("arena: tentando %lu MB -> %p", (unsigned long)sizesMB[i], p);
        if (p) {
            pspArena     = (unsigned char *)p;
            pspArenaSize = sz;
            break;
        }
    }
    if (!pspArena) return;
    pspArenaHead         = (PspBlk *)pspArena;
    pspArenaHead->size   = pspArenaSize - sizeof(PspBlk);
    pspArenaHead->prev   = NULL;
    pspArenaHead->next   = NULL;
    pspArenaHead->isFree = 1;
}

// Quando uma alocacao falha, tenta de outras formas e registra o que funcionou
static void *PspAllocRetry(size_t n, const char *tag, int err)
{
    PspLog("  [%s] alocacao de %lu bytes falhou (errno=%d). Tentando alternativas:", tag, (unsigned long)n, err);
    void *p = malloc(n);
    PspLog("    de novo malloc(n) -> %p", p);
    if (p) return p;
    p = memalign(64, n);
    PspLog("    memalign(64, n) -> %p", p);
    return p;
}

static void *PspAllocAny(size_t n, const char *tag)
{
    void *p = NULL;
    if (pspArena && n >= PSP_ARENA_MIN) p = PspArenaAlloc(n);
    if (p) {
        if (pspLogReady && n >= 128 * 1024) PspLog("%s(%lu KB) -> arena", tag, (unsigned long)(n / 1024));
        return p;
    }
    p       = malloc(n);
    int err = errno;
    if (pspLogReady && (n >= 128 * 1024 || !p)) PspLog("%s(%lu KB) -> %s", tag, (unsigned long)(n / 1024), p ? "libc" : "FALHOU");
    if (!p && pspLogReady) {
        p = PspAllocRetry(n, tag, err);
        if (!p) PspMem("falha de alocacao");
    }
    return p;
}

static void PspFreeAny(void *p)
{
    if (!p) return;
    if (PspInArena(p))
        PspArenaFree(p);
    else
        free(p);
}

void *operator new(size_t n)
{
    void *p = PspAllocAny(n, "new");
    if (!p) throw std::bad_alloc();
    return p;
}
void *operator new[](size_t n)
{
    void *p = PspAllocAny(n, "new[]");
    if (!p) throw std::bad_alloc();
    return p;
}
void operator delete(void *p) noexcept { PspFreeAny(p); }
void operator delete[](void *p) noexcept { PspFreeAny(p); }
void operator delete(void *p, size_t) noexcept { PspFreeAny(p); }
void operator delete[](void *p, size_t) noexcept { PspFreeAny(p); }

// Alocacoes feitas pelo SDL
static SDL_malloc_func pspOrigMalloc;
static SDL_calloc_func pspOrigCalloc;
static SDL_realloc_func pspOrigRealloc;
static SDL_free_func pspOrigFree;

static void *PspSDLMalloc(size_t n)
{
    if (pspArena && n >= PSP_ARENA_MIN) {
        void *p = PspArenaAlloc(n);
        if (p) return p;
    }
    void *p = pspOrigMalloc(n);
    int err = errno;
    if (pspLogReady && (n >= 128 * 1024 || !p)) PspLog("SDL malloc(%lu KB) -> %s", (unsigned long)(n / 1024), p ? "libc" : "FALHOU");
    if (!p && pspLogReady) p = PspAllocRetry(n, "SDL malloc", err);
    return p;
}
static void *PspSDLCalloc(size_t a, size_t b)
{
    size_t n = a * b;
    if (pspArena && n >= PSP_ARENA_MIN) {
        void *p = PspArenaAlloc(n);
        if (p) {
            memset(p, 0, n);
            if (pspLogReady && n >= 128 * 1024) PspLog("SDL calloc(%lu KB) -> arena", (unsigned long)(n / 1024));
            return p;
        }
    }
    void *p = pspOrigCalloc(a, b);
    int err = errno;
    if (pspLogReady && (n >= 128 * 1024 || !p)) PspLog("SDL calloc(%lu KB) -> %s", (unsigned long)(n / 1024), p ? "libc" : "FALHOU");
    if (!p && pspLogReady) {
        p = PspAllocRetry(n, "SDL calloc", err);
        if (p) memset(p, 0, n);
    }
    return p;
}
static void *PspSDLRealloc(void *q, size_t n)
{
    if (q && PspInArena(q)) {
        void *p = PspArenaRealloc(q, n);
        if (!p && pspLogReady) PspLog("SDL realloc(%lu KB) na arena -> FALHOU", (unsigned long)(n / 1024));
        return p;
    }
    if (!q && pspArena && n >= PSP_ARENA_MIN) {
        void *p = PspArenaAlloc(n);
        if (p) return p;
    }
    void *p = pspOrigRealloc(q, n);
    if (pspLogReady && (n >= 128 * 1024 || !p)) PspLog("SDL realloc(%lu KB) -> %s", (unsigned long)(n / 1024), p ? "libc" : "FALHOU");
    return p;
}
static void PspSDLFree(void *p)
{
    if (!p) return;
    if (PspInArena(p))
        PspArenaFree(p);
    else
        pspOrigFree(p);
}

static void PspHeapProbe()
{
    unsigned long sizes[] = { 1024, 4096, 8192, 16384 };
    for (int i = 0; i < 4; ++i) {
        void *volatile p = malloc(sizes[i] * 1024);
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
    PspArenaInit();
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
