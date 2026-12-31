#pragma once
#include <stddef.h>
#include <stdint.h>

// Non-owning parameters. The platform copies bytes that it needs after a call.
typedef struct { double x, y, w, h; } SlRect;
typedef struct { int32_t kind, key, mods, data; double x, y, delta; } SlEvent;
typedef const char *SlBytes;

#ifdef __cplusplus
extern "C" {
#endif
#define SL(result, name, args, call) result ui_##name args;
#include "api.def"
#undef SL

typedef struct {
#define SL(result, name, args, call) result (*name) args;
#include "api.def"
#undef SL
} SlDesktop;
typedef const SlDesktop *(*SlLoad)(size_t);
#ifdef __cplusplus
}
#endif
