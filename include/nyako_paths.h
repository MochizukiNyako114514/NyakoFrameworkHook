#ifndef NYAKO_PATHS_H
#define NYAKO_PATHS_H

#include "nyako_storage_paths.h"

#include <dlfcn.h>
#include <string.h>
#include <stdio.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#include <android/log.h>

#ifdef __cplusplus
extern "C" {
#endif

static inline const char* nyako_get_base_dir(void) {
    static char g_base[512] = {0};
    static int g_init = 0;
    if (g_init) return g_base;

    Dl_info info;
    if (dladdr((const void*)nyako_get_base_dir, &info) && info.dli_fname) {
        strncpy(g_base, info.dli_fname, sizeof(g_base) - 1);
        char* s = strrchr(g_base, '/');
        if (s) *s = '\0';
        g_init = 1;
        return g_base;
    }

    FILE* f = fopen("/proc/self/maps", "r");
    if (f) {
        char line[1024];
        while (fgets(line, sizeof(line), f)) {
            if (strstr(line, "libnyako_core.so") && strstr(line, "r-xp")) {
                if (sscanf(line, "%*x-%*x %*s %*x %*s %*s %511s", g_base) == 1) {
                    char* s = strrchr(g_base, '/');
                    if (s) *s = '\0';
                    g_init = 1; fclose(f); return g_base;
                }
            }
        }
        fclose(f);
    }
    strcpy(g_base, "/system/lib64"); g_init = 1;
    return g_base;
}

static inline const char* nyako_resolve(const char* rel, char* out, size_t sz) {
    snprintf(out, sz, "%s/%s", nyako_get_base_dir(), rel);
    return out;
}

typedef int (*nyako_hook_cb_t)(const char* name, const char* path, void* user);
static inline int nyako_scan_hooks(const char* dir, nyako_hook_cb_t cb, void* user) {
    if (!cb) return -1;
    const char* dirs[16]; int nd = 0;
    if (dir) { dirs[nd++] = dir; }
    else {
        dirs[nd++] = nyako_get_base_dir();
        const char* sd[] = {"/system/lib64","/vendor/lib64",
            NYAKO_PLUGIN_DIR,NULL};
        for (int i = 0; sd[i] && nd < 15; i++)
            if (access(sd[i], F_OK) == 0) dirs[nd++] = sd[i];
    }
    int found = 0;
    for (int d = 0; d < nd; d++) {
        DIR* dp = opendir(dirs[d]); if (!dp) continue;
        struct dirent* e;
        while ((e = readdir(dp)) != NULL) {
            const char* n = e->d_name;
            size_t len = strlen(n);
            if (strncmp(n, "libNyako_hook_", 14) == 0 && len > 3
                && strcmp(n + len - 3, ".so") == 0) {
                char full[1024]; snprintf(full, sizeof(full), "%s/%s", dirs[d], n);
                if (cb(n, full, user) != 0) { closedir(dp); return found + 1; }
                found++;
            }
        }
        closedir(dp);
    }
    return found;
}

static inline int nyako_find_lib(const char* name, char* out, size_t sz) {
    const char* dirs[] = {nyako_get_base_dir(), "/system/lib64",
        "/vendor/lib64", NYAKO_PLUGIN_DIR, NULL};
    for (int i = 0; dirs[i]; i++) {
        snprintf(out, sz, "%s/%s", dirs[i], name);
        if (access(out, F_OK) == 0) return 0;
    }
    return -1;
}

#ifdef __cplusplus
}
#endif
#endif
