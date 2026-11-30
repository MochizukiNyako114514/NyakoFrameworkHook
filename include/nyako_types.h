#ifndef NYAKO_TYPES_H
#define NYAKO_TYPES_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Note: NyakoHookCallback is redefined in nyako_enhanced_api.h.
// The legacy version is kept here under a different name for compatibility.
typedef void (*NyakoHookCallback_Legacy)(void* args, void* result);
typedef void* (*NyakoNativeHook)(void* target, void* hook_func);

typedef struct {
    void*    target_addr;
    void*    hook_func;
    void*    trampoline;
    uint8_t  original_code[64];
    size_t   code_size;
    int      active;
} NyakoHookEntry;

typedef struct {
    const char* name;
    const char* version;
    void*       handle;
} NyakoPluginInfo;

typedef struct {
    char       name[64];
    char       scope[128];
    char       api[128];
    char       desc[256];
    char       path[512];
    char       file_name[128];
    char       source[128];
    uint32_t   version;
    int        enabled;
    void*      handle;
} NyakoPluginRecord;

typedef struct {
    void*    trampoline;
    uint8_t  saved_code[20];
} NyakoInlineHookInfo;

#ifdef __cplusplus
}
#endif

#endif
