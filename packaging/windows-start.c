// Used only by the MinGW cross-build from Blood IR. The native Blood build
// uses Microsoft's CRT directly. MinGW's narrow argv can use a legacy code page.
#include <windows.h>
#include <stdlib.h>

extern int main(int argc, char **argv, char **envp);
int wmain(int count, wchar_t **wide) {
    char **args = calloc((size_t)count+1, sizeof(*args));
    if (!args) return 1;
    int result = 1;
    for (int i=0; i<count; ++i) {
        int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide[i], -1, NULL, 0, NULL, NULL);
        if (!n || !(args[i] = malloc(n))) goto cleanup;
        if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide[i], -1, args[i], n, NULL, NULL)) goto cleanup;
    }
    result = main(count, args, _environ);
cleanup:
    for (int i=0; i<count; ++i) free(args[i]);
    free(args);
    return result;
}
