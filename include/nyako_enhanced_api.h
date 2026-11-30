// ============================================================================
// Simplified nyako_enhanced_api.h
// Removed anti-obfuscation APIs.
// ============================================================================

#ifndef NYAKO_ENHANCED_API_H
#define NYAKO_ENHANCED_API_H

#include <jni.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// 1. Before/After Hook (C callbacks)
// ============================================================================
// Implementation notes (dispatcher method copy + per-hook native pointer):
//   - Target parameters and return values must all be reference types
//     (including void returns), with at most 3 parameters. Otherwise
//     installation fails with -1; use method replacement rules +
//     NyakoBridge.invokeOriginal for full signatures (see
//     plugins/common/NyakoBridge.java and docs/04-legacy-rule-and-bridge.md).
//   - The plugin dex must already be bound in the process
//     (com.nyako.NyakoBridge provides the dispatcher entry points).
//   - before/after callbacks run synchronously on the calling thread. Modify
//     ctx.args before calling the original to change arguments; set
//     ctx.skip_original = true to skip the original; after callbacks can read
//     ctx.result.
//   - Exceptions thrown by the original stay pending and propagate (same as
//     common hook frameworks).

typedef struct {
    jvalue*     args;           // Method argument array
    int         arg_count;      // Argument count
    jvalue*     result;         // Return value (in after callback)
    jobject     thiz;           // this object (non-static methods)
    jmethodID   method;         // Hooked method
    void*       user_data;      // User data
    bool        skip_original;  // Whether to skip the original method
} NyakoHookContext;

typedef void (*NyakoHookCallback)(NyakoHookContext* ctx);

typedef void* NyakoMethodHook;

// Installs a before/after hook.
int nyako_install_method_hook_ex(JNIEnv* env,
                                 jclass target_class,
                                 const char* method_name,
                                 const char* signature,
                                 NyakoHookCallback before_cb,
                                 NyakoHookCallback after_cb,
                                 void* user_data,
                                 NyakoMethodHook** out_hook);

// Uninstalls a hook.
int nyako_uninstall_method_hook(NyakoMethodHook* hook);

// Calls the original method from inside a hook.
jvalue nyako_call_original_method(NyakoMethodHook* hook, jobject thiz, jvalue* args);

// ============================================================================
// 2. JNI function table interception
// ============================================================================

typedef jint (*RegisterNativesCallback)(JNIEnv* env,
                                       jclass clazz,
                                       const JNINativeMethod* methods,
                                       jint nMethods,
                                       void* user_data);

typedef struct {
    const char* class_pattern;          // Class name pattern (NULL = all classes)
    const char* method_pattern;         // Method name pattern (NULL = all methods)
    RegisterNativesCallback callback;   // Callback function
    void*       user_data;              // User data
    bool        block_registration;     // Whether to block registration
} RegisterNativesFilter;

// Installs a RegisterNatives interceptor.
int nyako_intercept_register_natives(const RegisterNativesFilter* filter);

// Removes an interceptor. Fields are matched one by one
// (class_pattern/method_pattern/callback/user_data); NULL fields are wildcards.
// When the list is empty, the function table slot is restored.
int nyako_remove_register_natives_filter(RegisterNativesFilter* filter);

// Removes all RegisterNatives interceptors and restores the function table.
int nyako_remove_register_natives_intercept(void);

// ============================================================================
// 3. JIT compiler control
// ============================================================================

typedef enum {
    NYAKO_JIT_NONE = 0,         // Disable JIT (force interpreter)
    NYAKO_JIT_BASELINE = 1,     // Baseline compilation
    NYAKO_JIT_OPTIMIZED = 2,    // Optimized compilation
} NyakoJitMode;

// Sets the JIT mode for a method.
int nyako_set_method_jit_mode(jmethodID method, NyakoJitMode mode);

// Deoptimizes a method (forces interpretation).
int nyako_deoptimize_method(jmethodID method);

// Extended deoptimization (env is kept for signature compatibility only).
int nyako_deoptimize_method_ex(JNIEnv* env, jmethodID method, bool clear_cache);

// Clears the JIT cache.
int nyako_clear_jit_cache(void);

// ============================================================================
// 4. Hook status queries
// ============================================================================

typedef enum {
    NYAKO_HOOK_STATUS_NONE = 0,
    NYAKO_HOOK_STATUS_ACTIVE = 1,
    NYAKO_HOOK_STATUS_DISABLED = 2,
    NYAKO_HOOK_STATUS_ERROR = 3,
} NyakoHookStatus;

typedef struct {
    void*             address;
    NyakoHookStatus   status;
    void*             original;
    void*             trampoline;
    const char*       type;         // "plt", "inline", "java"
    uint64_t          install_time;
    uint32_t          hit_count;
} NyakoHookInfo;

// Queries hook status.
int nyako_query_hook_status(void* address, NyakoHookInfo* info);

// Lists all hooks.
int nyako_list_hooks(NyakoHookInfo* out_array, int max_count);

// Hook statistics.
typedef struct {
    int total_hooks;
    int plt_hooks;
    int inline_hooks;
    int java_hooks;
    int active_hooks;
    int failed_hooks;
} NyakoHookStats;

int nyako_get_hook_statistics(NyakoHookStats* stats);

// ============================================================================
// 5. Exact package matching (6 modes)
// ============================================================================

typedef enum {
    NYAKO_MATCH_EXACT = 0,      // Exact match
    NYAKO_MATCH_PREFIX,         // Prefix match
    NYAKO_MATCH_SUFFIX,         // Suffix match
    NYAKO_MATCH_CONTAINS,       // Substring match
    NYAKO_MATCH_WILDCARD,       // Wildcard (* ?)
    NYAKO_MATCH_REGEX,          // Regular expression
} NyakoMatchMode;

// Generic process matching.
bool nyako_match_process(const char* process_name, const char* pattern,
                        NyakoMatchMode mode);

// Exact package matching (handles the :service suffix).
bool nyako_match_package_exact(const char* process_name, const char* package);

// ============================================================================
// 6. Inline hook by symbol name
// ============================================================================

// Hooks by symbol name.
int nyako_hook_inline_symbol(const char* lib_name, const char* symbol,
                             void* hook_func, void** orig_func);

// Hooks by module + offset.
int nyako_hook_inline_offset(const char* lib_name, uintptr_t offset,
                             void* hook_func, void** orig_func);

// Deferred hook (when the library is not loaded yet).
int nyako_hook_when_loaded(const char* lib_name, const char* symbol,
                           void* hook_func, void** orig_func);

// Deferred hook by offset.
int nyako_hook_offset_when_loaded(const char* lib_name, uintptr_t offset,
                                  void* hook_func, void** orig_func);

// ============================================================================
// 7. Byte-pattern hooking
// ============================================================================

typedef struct {
    uint8_t*    pattern;        // Byte pattern
    char*       mask;           // Mask ('x' = exact, '?' = any)
    size_t      length;         // Pattern length
} NyakoBytePattern;

// Creates a pattern (supports the "48 8B ?? C3" format).
NyakoBytePattern* nyako_pattern_create(const char* pattern_str);

void nyako_pattern_destroy(NyakoBytePattern* pattern);

// Searches memory for the pattern.
void* nyako_find_by_pattern(const char* lib_name, uintptr_t start_offset,
                           uintptr_t end_offset, const NyakoBytePattern* pattern);

// Searches all loaded modules.
int nyako_find_by_pattern_all(const NyakoBytePattern* pattern,
                              void** out_addresses, int max_count);

// ARM64 instruction pattern matching.
typedef enum {
    NYAKO_ARM64_RET,            // C0 03 5F D6
    NYAKO_ARM64_BR,             // ?? 00 1F D6
    NYAKO_ARM64_BLR,            // ?? 00 3F D6
    NYAKO_ARM64_MOV_X0,         // 00 00 80 D2...
    NYAKO_ARM64_LDR_X0,         // 00 ?? ?? 58...
} NyakoArm64Pattern;

void* nyako_find_arm64_instruction(const char* lib_name, NyakoArm64Pattern type,
                                  uintptr_t start_offset, uintptr_t end_offset);

// ============================================================================
// 8. .gnu_debugdata symbol resolution
// ============================================================================

typedef struct {
    char        name[256];
    uintptr_t   offset;
    size_t      size;
    uint8_t     type;       // STT_FUNC, STT_OBJECT, etc.
    uint8_t     bind;       // STB_LOCAL, STB_GLOBAL, etc.
} NyakoDebugSymbol;

// Parses .gnu_debugdata. XZ decompression requires an xz command on the
// device; returns -1 when unavailable.
int nyako_parse_gnu_debugdata(const char* lib_path);

// Finds a debug symbol and returns a virtual address relative to the module
// base (the caller must add the module base). If the library has not been
// parsed yet, one .gnu_debugdata attempt is made automatically. lib_name may
// be a library name or a path.
void* nyako_find_debug_symbol(const char* lib_name, const char* symbol_name);

// Lists all debug symbols. Returns the total symbol count; only the first
// max_count entries are copied.
int nyako_list_debug_symbols(const char* lib_name, NyakoDebugSymbol* out_array,
                            int max_count);

// Searches symbols by substring (same semantics as above).
int nyako_search_debug_symbols(const char* lib_name, const char* pattern,
                              NyakoDebugSymbol* out_array, int max_count);

// Preloads libart symbols (prefers /apex/com.android.art/lib64/libart.so).
int nyako_preload_art_symbols(void);

// Loads a text symbol table (one "<name> <hexaddr> <size>" per line, '#'
// comments). The cache key is the file basename without its extension.
int nyako_load_symbol_file(const char* symbol_file);

// ============================================================================
// 9. Generic JNI function hook (experimental)
// ============================================================================

// Intercepts common JNI calls by rewriting slots in the JNINativeInterface
// function table (all JNIEnv objects in a process share one table). Filters
// perform strstr substring matching on the primary string argument.
//
// Notes:
// - Hot functions (GetStringUTFChars / GetMethodID, etc.) pass straight
//   through when no filter matches; each call only adds one branch.
// - This layer is independent from the inline hooks used by the Java method
//   replacement engine: the function table hook fires first, then the ART
//   implementation runs.
// - Interception applies to the entire process, including the framework's
//   own JNI calls (be careful with very broad filters).
// - Callbacks run outside the framework's internal lock and may call JNI and
//   this module's APIs normally.

// Callback arguments: arg0 = primary string argument (see
// nyako_jni_hookable_functions for per-function semantics), arg1 = secondary
// string argument (the method signature for GetMethodID-style functions; NULL
// for others). Note: for GetStringUTFChars, arg0 is temporary content owned
// by the framework and released immediately after the callback returns; copy
// it if you need to keep it. For other functions, arg0 is the caller's buffer
// and remains valid for the duration of the call.
typedef void (*NyakoJniFilterCallback)(const char* function_name,
                                       const char* arg0,
                                       const char* arg1,
                                       void* user_data);

typedef struct {
    const char* function_name;        // See nyako_jni_hookable_functions()
    const char* match_pattern;        // Substring match on arg0; NULL = match all
    NyakoJniFilterCallback callback;  // Called on each hit (NULL = block only)
    void*       user_data;
    int         block;                // Non-zero: skip the original (see below)
} NyakoJniFilter;

// Block semantics per function (returns the function's valid empty value and
// throws the corresponding JNI exception when needed):
//   FindClass                              -> NULL + ThrowNew(NoClassDefFoundError)
//   GetMethodID / GetStaticMethodID        -> NULL + ThrowNew(NoSuchMethodError)
//   GetFieldID / GetStaticFieldID          -> NULL + ThrowNew(NoSuchFieldError)
//   GetStringUTFChars / NewStringUTF       -> NULL + ThrowNew(OutOfMemoryError)
//   ReleaseStringUTFChars / DeleteGlobalRef-> skip the original operation (no-op)
//   NewGlobalRef                           -> NULL

// Installs a filter. Returns -1 if function_name is not in the supported list.
// The first filter for a function rewrites its function table slot; later
// calls only append filters.
int nyako_hook_jni_function(const NyakoJniFilter* filter);

// Removes filters. function_name = NULL removes all filters and restores the
// whole function table; otherwise all filters for that function are removed,
// and its slot is restored when no filters remain.
int nyako_unhook_jni_function(const char* function_name);

// Lists supported function names (static array; do not free; count may be
// NULL). Currently supported: FindClass, GetMethodID, GetStaticMethodID,
// GetFieldID, GetStaticFieldID, GetStringUTFChars, ReleaseStringUTFChars,
// NewStringUTF, NewGlobalRef, DeleteGlobalRef.
// Primary string arguments: FindClass=class name; Get*MethodID/Get*FieldID=
// method/field name (secondary argument=signature); GetStringUTFChars=string
// content; NewStringUTF=content; ReleaseStringUTFChars=chars content;
// NewGlobalRef/DeleteGlobalRef have no string argument (match_pattern must be
// NULL).
const char* const* nyako_jni_hookable_functions(int* count);

#ifdef __cplusplus
}
#endif

#endif // NYAKO_ENHANCED_API_H
