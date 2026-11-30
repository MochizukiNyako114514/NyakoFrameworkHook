#ifndef NYAKO_SIMPLE_PLUGIN_H
#define NYAKO_SIMPLE_PLUGIN_H

// ============================================================================
// Nyako simple plugin API
// ============================================================================
//
// Entry contract:
//   1. implement  int nyako_plugin_main(const char* process_name)
//        return 0        -> the plugin loads (hooks get installed)
//        return non-zero -> the plugin is skipped for this process
//   2. call NYAKO_PLUGIN_REGISTER() once — it exports nyako_plugin_entry
//   3. optional: implement int nyako_plugin_unload(void); without it the
//      core refuses to unload and the handle stays live until the scope
//      (process) restarts
//   4. metadata via NYAKO_PLUGIN_DEFINE(name, version, scope, desc):
//        scope "<package>"  -> the app with that package name; several
//                              targets may be comma/space separated
//                              ("com.example.app1, com.example.app2")
//        scope "android"    -> system_server
//        scope "systemui"   -> com.android.systemui
//        scope "*" / empty  -> matches NOTHING: hooks may only attach to
//                              apps the plugin explicitly declares — global
//                              scope plugins are skipped with a warning
//
// process_name is the process the plugin is being loaded into: the FULL
// package name from /proc/self/cmdline when available (this is what the
// zygote hook resolves and prefers), otherwise the — possibly 15-char
// truncated — comm name. Truncated names keep the FIRST 15 characters
// ("com.android.sett" for com.android.settings).
//
// Matching processes inside a plugin — prefer, in order:
//   nyako_match_package(p, "com.android.settings")   exact package match
//   nyako_is_system_server(p)                        framework process
//   nyako_is_process(p, ...)                         legacy substring match,
//                                                    avoid for new code
//
// Java method hooks (event-driven Java hook backend; existing NyakoRule ABI):
//   embed a dex — build.ps1 compiles plugins/<dir>/dex/*.java and generates
//   <dir>_plugin_dex_data / _len, where the symbol name derives from the
//   plugin DIRECTORY name (lib stripped, lowercased). Prebuilt .dex files
//   embed as <basename>_dex_data / _len — and describe the replacements
//   with a NyakoRule array passed to nyako_install_dex_data().
//
// Native hooks: nyako_hook_plt / nyako_hook_inline (see nyako_core.h and
// nyako_enhanced_api.h for the richer API).
// ============================================================================

#include <jni.h>
#include <android/log.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

int nyako_plugin_main(const char* process_name);

#define PLUGIN_LOG(tag, ...) __android_log_print(ANDROID_LOG_INFO, tag, __VA_ARGS__)

// Legacy substring containment. Kept for compatibility with old plugins;
// use nyako_match_package() for real matching.
static inline int nyako_is_process(const char* process_name, const char* pattern) {
    if (!process_name || !pattern) return 0;
    return strstr(process_name, pattern) != NULL;
}

// Exact package match. process_name may be the full package
// ("com.example.app"), a package-prefixed process ("com.example.app:svc")
// or a 15-char comm truncation ("com.example.ap"). A scope naming a
// specific sub-process ("com.example:svc") only matches that exact process;
// the base package matches the package and any ":"-suffixed process.
// Also tolerates some OEM ROMs where the first character of the comm
// name is clobbered ("ystem_server"-style).
static inline int nyako_match_package(const char* process_name, const char* package) {
    if (!process_name || !package) return 0;

    // 1. Exact full match (covers explicit ":svc" scopes).
    if (strcmp(process_name, package) == 0) return 1;

    // A specific-process scope never matches the base package.
    if (strchr(package, ':')) return 0;

    // 2. Base package: strip a ":service" suffix from the process side.
    const char* colon = strchr(process_name, ':');
    size_t plen = colon ? (size_t)(colon - process_name) : strlen(process_name);
    size_t xlen = strlen(package);
    if (plen == xlen && strncmp(process_name, package, plen) == 0) return 1;

    // 3. comm truncation, BOTH directions: standard Linux comm keeps the
    //    FIRST 15 characters; some OEM ROMs keep the LAST 15
    //    ('com.android.settings' -> 'ndroid.settings').
    if (xlen > 15 && plen == 15) {
        if (strncmp(process_name, package, 15) == 0) return 1;
        if (strncmp(process_name, package + (xlen - 15), 15) == 0) return 1;
    }

    // 4. Some OEM ROMs clobber the first character (e.g. "ystem_server").
    if (xlen > 0 && plen == xlen - 1 &&
        strncmp(process_name, package + 1, plen) == 0) return 1;

    return 0;
}

// Running inside system_server? Accepts the real process names and the
// "android" package mapping the zygote hook applies.
static inline int nyako_is_system_server(const char* process_name) {
    if (!process_name) return 0;
    return (strcmp(process_name, "system_server") == 0 ||
            strcmp(process_name, "ystem_server") == 0 ||
            strcmp(process_name, "android") == 0);
}

int nyako_hook_plt(const char* lib_name, const char* symbol,
                   void* hook_func, void** orig_func);
int nyako_hook_inline(void* target_addr, void* hook_func, void** orig_func);

JNIEnv* nyako_get_jnienv(void);

typedef enum {
    NYAKO_OP_REPLACE_METHOD = 0,
    NYAKO_OP_REPLACE_CLASS  = 1,
    // Loose matching (hookAllMethods-style):
    //   - Aligns with every declared method of the target class that has the
    //     same name (covers all overloads).
    //   - Replacement methods must be public static, with all parameters
    //     declared as Object. Pick the form based on the target's staticness:
    //     instance target -> first parameter is `this` (arg count = target + 1);
    //     static target -> no receiver slot (arg count = target; pass NULL as
    //     this when invoking). If one name supports both forms, declare both
    //     with different parameter counts (Java erasure forbids same-name
    //     same-arity overloads).
    //   - Target parameters must be reference types; return may be a reference
    //     or void. Overloads with primitive parameters are skipped and logged
    //     (reference and primitive registers use different quick ABIs).
    //   - Use NyakoBridge.invokeOriginal to call the original method: slot =
    //     rule index, pass NULL as this for static targets, pass arguments as
    //     references; the bridge packs them with the target's real signature.
    NYAKO_OP_REPLACE_METHOD_LOOSE = 2,
} NyakoOp;

typedef struct {
    int         op;
    const char* target_class;   // class to hook, e.g. "com.example.target.Foo"
    const char* hook_class;     // replacement class from the embedded dex
    const char* method;         // method name to replace
    const char* hook_sig;       // exact hook signature: instance targets add a leading
                               // Object receiver; static targets have no receiver argument
} NyakoRule;

// Return 0 means accepted, not "every rule installed". Before package readiness the rules
// and DEX are copied/queued; after readiness they are attempted synchronously, without a timer.
// Individual missing/incompatible rules are reported by NyakoRuntime in logcat.
int nyako_install(const char* dex_path, const NyakoRule* rules, int n);

int nyako_install_dex_data(const unsigned char* dex_data, unsigned int dex_len,
                           const NyakoRule* rules, int n);

// Event-based startup (API addition; NyakoRule layout and existing exports are unchanged).
// Called synchronously when the target package's real ClassLoader is ready, before startup
// continues. If already ready, registration replays immediately on the registering thread.
// No Application is required: source_dir comes from LoadedApk.ApplicationInfo. For android
// (system_server), source_dir is empty. JNIEnv/local refs/path are valid only during callback.
// Keep the callback bounded: register hooks here, never sleep/wait for Application or do IO
// that depends on the application's main thread. Return 0 = registered/replayed, -1 = failed.
// Old cores do not export this API; plugins using it require the event-runtime core.
typedef void (*NyakoPackageReadyCallback)(JNIEnv* env, jobject class_loader,
                                          const char* source_dir, void* user_data);
int nyako_when_package_ready(NyakoPackageReadyCallback callback, void* user_data);

// ---- Java-side dex scanning (JNI, callable from replacement methods) ------
// Java contract (copy into the plugin dex/ next to NyakoBridge.java):
//   package com.nyako;
//   public final class NyakoDexScan {
//       public static native String[] findMethod(String apk, String clazz,
//               String method, String marker, String pkgPrefix,
//               int paramCount, String returnType, int max);
//   }
// Returns null = no match/error. On match: [0]=class name (com/foo/Bar),
// [1]=method name, [2]=signature. Parameters mirror NyakoDexQuery (null/empty
// = any; paramCount -1 = any). The framework auto-registers natives for the
// full name com.nyako.NyakoDexScan after installing rules; if the class is
// absent these natives are unavailable (C-side scanning still works).

int nyako_dexscan_bind(JNIEnv* env, jobject plugin_loader);

// ---- Native-side dex scanning (C, callable from the plugin entry/threads) --
// See include/nyako_dexscan.h; APK results are cached per process (invalidated
// by dev/ino/size/mtime).

// ---------------------------------------------------------------------------
// Resource injection
//
// Attaches a resource APK to the target app's AssetManager:
//   NYAKO_RES_APPEND  Append - new strings/drawables/layouts can be resolved
//                     through getIdentifier/inflate; existing resources with
//                     the same name are not overwritten.
//   NYAKO_RES_PREPEND Prepend - same-name resources take priority over the
//                     app's own resources (override semantics). Requires API
//                     28+ (setApkAssets); older systems fall back to append
//                     and log a warning (NyakoRes).
//
// Both APIs run asynchronously (wait for Application readiness, up to
// 240 x 0.5s). A return value of 0 only means queued; check logcat tag
// "NyakoRes". The same path is injected only once per process (idempotent).
// Resource resolution uses (type_id, entry_id) slots, not names:
//   To override compile-time references (layout IDs / R.xx constants) with
//   PREPEND, build the override APK against the target APK so resource IDs
//   match (aapt2 link -I target.apk); matching names alone is not enough.
//   Name-based access (getIdentifier) does not have this restriction.
//   APPEND only adds entries and never shadows existing slots, so any package
//   name works.
// ---------------------------------------------------------------------------

#define NYAKO_RES_APPEND   0
#define NYAKO_RES_PREPEND  1

// Injects a resource APK that already exists on the device.
int nyako_inject_resource_apk(const char* apk_path, int flags);

// Injects embedded data (for example <name>_res_data/<name>_res_len from
// <name>_res.h, generated by the build script from *.apk in the plugin
// directory). The data is copied and may be released immediately after return.
int nyako_inject_resource_data(const unsigned char* apk_data,
                               unsigned int apk_len, int flags);

// ---------------------------------------------------------------------------
// Embedded asset materialization: writes arbitrary binaries embedded in the
// plugin .so (the build script generates <stem>_asset.h with symbols
// <stem>_asset_data / <stem>_asset_len for each file under assets/) to an
// app-readable location for embedded dex code, e.g. MediaPlayer can play
// <filesDir>/nyako_assets/demo_music.flac directly.
//
// Asynchronous (wait for Application readiness, up to 240 x 0.5s); return 0 =
// queued; check logcat tag "NyakoRes". Target path:
// <filesDir>/nyako_assets/<name> (fallback /data/local/nyako/state/assets/).
// Existing files with the same size are skipped (no rewrite across process
// restarts). Data is copied and may be released immediately after return.
// ---------------------------------------------------------------------------

typedef struct {
    const char*     name;    // relative file name (no '/' and must not start with '.')
    const unsigned char* data;
    unsigned int    len;
} NyakoAsset;

int nyako_materialize_assets(const NyakoAsset* assets, int n);

// Optional entry-based Java API; legacy NyakoRule/SO contracts remain unchanged.
// so_anchor points into THIS plugin SO (e.g. nyako_plugin_main). Bytes are copied before return.
// 0 = queued/accepted, not proof that the Java entry or every hook succeeded.
int nyako_load_java_module(const unsigned char* dex, unsigned int length,
                          const char* module_id, const void* so_anchor, const char* entry_class,
                          const NyakoAsset* assets, int asset_count);

// Bind Java native declarations to functions in this already-loaded plugin SO.
// class_name uses dots; signature is a JNI descriptor. No System.load/JNI_OnLoad.
// Binding completes before entry construction; classes must belong to module DEX.
typedef struct {
    const char* class_name;
    const char* method_name;
    const char* signature;
    void* function;
} NyakoModuleNativeMethod;
int nyako_load_java_module_ex(const unsigned char* dex, unsigned int length,
                             const char* module_id, const void* so_anchor, const char* entry_class,
                             const NyakoAsset* assets, int asset_count,
                             const NyakoModuleNativeMethod* methods, int method_count);

extern int nyako_hook_plt(const char*, const char*, void*, void**);
extern int nyako_hook_inline(void*, void*, void**);
extern JNIEnv* nyako_get_jnienv(void);
extern int nyako_install(const char*, const NyakoRule*, int);
extern int nyako_install_dex_data(const unsigned char*, unsigned int,
                                  const NyakoRule*, int);
extern int nyako_dexscan_bind(JNIEnv* env, jobject plugin_loader);
extern int nyako_inject_resource_apk(const char*, int);
extern int nyako_inject_resource_data(const unsigned char*, unsigned int, int);

// Export attribute = extern "C" (C++ only) + default visibility. extern "C"
// is intentional: the macro expands in the plugin translation unit (outside
// this header's extern "C" block). Without C linkage, the core's
// dlsym("nyako_plugin_entry") would not find a C++ plugin's entry point due
// to name mangling. C plugins are unaffected.
#ifdef __cplusplus
#define NYAKO_EXPORT extern "C" __attribute__((visibility("default")))
#else
#define NYAKO_EXPORT __attribute__((visibility("default")))
#endif

#define NYAKO_PLUGIN_DEFINE(name_str, ver, scope_str, desc_str) \
    NYAKO_EXPORT const char* nyako_plugin_get_name(void) { return name_str; } \
    NYAKO_EXPORT uint32_t nyako_plugin_get_version(void) { return ver; } \
    NYAKO_EXPORT const char* nyako_plugin_get_scope(void) { return scope_str; } \
    NYAKO_EXPORT const char* nyako_plugin_get_desc(void) { return desc_str; } \
    NYAKO_EXPORT const char* nyako_plugin_get_api(void) { return scope_str; }

#define NYAKO_PLUGIN_REGISTER() \
    NYAKO_EXPORT int nyako_plugin_entry(const char* process_name) { \
        return nyako_plugin_main(process_name); \
    }

// Legacy scope containment — prefer the framework's scope matching plus
// nyako_match_package() inside plugins.
static inline int nyako_match_scope(const char* process_name, const char* scope) {
    if (!process_name || !scope) return 0;
    return strstr(process_name, scope) != NULL;
}

#ifdef __cplusplus
}
#endif

#endif
