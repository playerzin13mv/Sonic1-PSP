#include "RetroEngine.hpp"

#include <stdarg.h>
#include <stdlib.h>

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
static void PspLog(const char *fmt, ...)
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
