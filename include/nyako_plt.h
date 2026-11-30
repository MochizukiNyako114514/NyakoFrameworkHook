#ifndef NYAKO_PLT_H
#define NYAKO_PLT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    void*  got_addr;
    void*  orig_value;
    void*  hook_func;
    char   lib_name[128];
    char   sym_name[128];
} PltHookEntry;

int nyako_plt_hook(const char* lib_name, const char* sym_name,
                    void* hook_func, PltHookEntry* out_entry);

int nyako_plt_unhook(PltHookEntry* entry);

void* nyako_plt_find_symbol(const char* lib_name, const char* sym_name);

#ifdef __cplusplus
}
#endif

#endif
