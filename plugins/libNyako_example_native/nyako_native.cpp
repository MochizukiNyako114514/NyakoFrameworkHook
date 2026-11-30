// -----------------------------------------------------------------------------
// Nyako SDK - native inline hook example
//
// Demonstrates an inline hook on libc open(). It only logs paths containing
// "nyako_demo_block" and does not change the original behavior. Real plugins
// should hook only the functions they need.
//
// PLT/GOT hooks use nyako_hook_plt("target.so", "symbol", ...) and only
// intercept calls made by other modules into that library. Inline hooks patch
// instructions at an absolute function address and catch all in-process calls.
// -----------------------------------------------------------------------------
#include "nyako_simple_plugin.h"
#include "nyako_enhanced_api.h"

#include <android/log.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <stdarg.h>
#include <string.h>

#define TAG "NyakoNativeDemo"
#define DEMO_LOG(...) __android_log_print(ANDROID_LOG_INFO, TAG, __VA_ARGS__)

static int (*g_original_open)(const char*, int, ...) = nullptr;

static int hook_open(const char* path, int flags, ...) {
    mode_t mode = 0;
    if (flags & (O_CREAT | O_TMPFILE)) {
        va_list ap;
        va_start(ap, flags);
        mode = static_cast<mode_t>(va_arg(ap, int));
        va_end(ap);
    }

    if (path && strstr(path, "nyako_demo_block")) {
        DEMO_LOG("open() sees demo path: %s", path);
    }

    // Call the original function. The hook signature must match it exactly.
    return g_original_open(path, flags, mode);
}

int nyako_plugin_main(const char* process_name) {
    if (!nyako_match_package(process_name, "com.example.target")) return 1;

    // RTLD_DEFAULT: look up open in the process-global symbol scope.
    void* target = dlsym(RTLD_DEFAULT, "open");
    if (!target) {
        DEMO_LOG("open not found");
        return 1;
    }

    if (nyako_hook_inline(target, reinterpret_cast<void*>(hook_open),
                          reinterpret_cast<void**>(&g_original_open)) != 0) {
        DEMO_LOG("inline hook open failed");
        return 1;
    }

    DEMO_LOG("inline hook open installed");
    return 0;
}

NYAKO_PLUGIN_REGISTER()
NYAKO_PLUGIN_DEFINE("Native Demo", 1, "com.example.target",
                    "Minimal inline hook example for libc open()")
