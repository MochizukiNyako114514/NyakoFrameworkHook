#ifndef NYAKO_DEXSCAN_H
#define NYAKO_DEXSCAN_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Native dex scanner: finds methods in classes*.dex inside a target APK.
//
// Provides common dex queries (string marker / class name / method name /
// parameter count / return type) in pure native code (zip + zlib + dex
// parsing), with no external dependency. Typical uses:
//   1. OTA fallback: relocate a class/method by a string marker when the
//      exact class name changes.
//   2. Runtime signature resolution: look up the full signature (including
//      concrete parameter types) from class + method name, then build a
//      NyakoRule dynamically instead of maintaining an offline table.
//
// Notes:
// - Marker matching linearly scans const-string instructions in the method
//   body and is best-effort. Class + method lookup is exact and uses dex
//   metadata directly.
// - Parsing one APK (mmap + per-dex inflate) usually takes tens of
//   milliseconds; call it only when needed.
// ============================================================================

typedef struct {
    const char* class_name;      // Target class: "com/foo/Bar" or "Lcom/foo/Bar;"; NULL = any
    const char* method_name;     // Method name; NULL = any
    const char* marker;          // String constant in the method body (equality match); NULL = any
    const char* package_prefix;  // Class-name prefix ("com/android/settings"); NULL = any
    int         param_count;     // Parameter count; -1 = any
    const char* return_type;     // Full type descriptor "Ljava/lang/String;"; NULL = any
} NyakoDexQuery;

typedef struct {
    char clazz[256];             // Class descriptor (com/foo/Bar form)
    char method[128];            // Method name
    char sig[256];               // Full signature "(params)return"
} NyakoDexMatch;

// Searches all classes*.dex inside the APK (zip container) for methods that
// match the query. Returns the number of matches (<= max_matches), or -1 on
// error (missing file / not a zip / no dex).
int nyako_dex_find_method(const char* apk_path, const NyakoDexQuery* q,
                          NyakoDexMatch* out, int max_matches);

#ifdef __cplusplus
}
#endif

#endif // NYAKO_DEXSCAN_H
