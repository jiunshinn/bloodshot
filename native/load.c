// Load only our application bundle. Never search the working directory or PATH.
#include "api.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static SlLoad load_platform(void) {
    wchar_t path[32768];
    DWORD n = GetModuleFileNameW(NULL, path, 32768);
    if (!n || n >= 32768) return NULL;
    wchar_t *base = wcsrchr(path, L'\\');
    if (!base || base - path > 32740) return NULL;
    wcscpy(base + 1, L"bloodshot_ui.dll");
    HMODULE m = LoadLibraryExW(path, NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    return m ? (SlLoad)GetProcAddress(m, "sl_desktop_v1") : NULL;
}
#else
#include <dlfcn.h>
#include <limits.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#define PLATFORM "libbloodshot_ui.dylib"
#else
#define PLATFORM "libbloodshot_ui.so"
#endif
static SlLoad load_platform(void) {
    char path[PATH_MAX];
#ifdef __APPLE__
    uint32_t len = sizeof path;
    char exe[PATH_MAX];
    if (_NSGetExecutablePath(exe, &len) || !realpath(exe, path)) return NULL;
#else
    ssize_t len = readlink("/proc/self/exe", path, sizeof path - 1);
    if (len <= 0 || len == sizeof path - 1) return NULL;
    path[len] = 0;
#endif
    char *base = strrchr(path, '/');
    if (!base || (size_t)(base + 1 - path) + sizeof PLATFORM > sizeof path) return NULL;
    strcpy(base + 1, PLATFORM);
    void *m = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!m) { fprintf(stderr, "%s\n", dlerror()); return NULL; }
    return (SlLoad)dlsym(m, "sl_desktop_v1");
}
#endif

static const SlDesktop *ui;
int32_t sl_connect(void) {
    SlLoad load = load_platform();
    ui = load ? load(sizeof *ui) : NULL;
    return ui != NULL;
}

#define SL(result, name, args, call) result sl_##name args { return ui->name call; }
#include "api.def"
