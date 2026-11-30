#ifndef NYAKO_WHITELIST_H
#define NYAKO_WHITELIST_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Process whitelist: PRESENCE-TRIGGERED — the whitelist is disabled by
// default and activates when /data/local/nyako/state/whitelist exists.
// The file is plain JSON, 0666, written atomically by the manager; the
// core re-reads it when file identity or nanosecond mtime/ctime changes.
// Only complete successful reads are cached; access failures fail closed.
// The only opt-out
// after the file exists is "enabled": false (the manager toggle writes
// that); an empty "processes" list blocks EVERY process.
//
// When active, only the listed processes get framework activation (plugin
// scan + hook install + state-file writes); every other process stays
// untouched. The blacklist skip rules still apply on top of this.
//
// Entry matching (checked in order):
//   1. exact match against the process name — the full package name from
//      /proc/self/cmdline is preferred (zygote hook resolves it first)
//   2. framework aliases: "android" <-> system_server,
//      "systemui" -> com.android.systemui
//   3. package prefix at a ':' boundary — "com.example" matches
//      "com.example:service" but NOT the different app "com.example.other"
//   4. 15-char comm truncation — comm keeps the FIRST 15 characters of the
//      package, so "com.android.sett" matches "com.android.settings"
//   5. trailing '*' wildcard — "com.example.*" matches com.example.<anything>
//
// When the file is missing, every process is allowed.

// Returns 1 if the process should be injected, 0 otherwise.
int nyako_whitelist_allows(const char* process_name);
// Internal complete-identity path; same file/on-off semantics, no comm guessing.
__attribute__((visibility("hidden"))) int nyako_whitelist_allows_complete(const char* process_name);

// Returns 1 if a whitelist file with enabled=true is present.
int nyako_whitelist_active(void);

// Number of entries in the active whitelist (0 if disabled or absent).
int nyako_whitelist_count(void);

// ------------------------------------------------------------------------
// Scope declaration gate — runs BEFORE any other framework action.
//
// /data/local/nyako/state/scopes holds one declared scope entry per line
// (written by the framework alongside manifest.json). A process that does
// not match ANY entry gets NOTHING from the framework: no logging, no
// plugin scan, no state-file writes, no JNI — the injected core .so stays
// completely passive inside it, so anti-hook detection sees no activity.
//
// Returns:
//   1  process is declared by at least one plugin -> proceed
//   0  process is NOT declared (or the scopes file exists but cannot be
//      read) -> the caller must return silently, doing NOTHING
//   -1 scopes file absent (first activation / invalidated after install)
//      -> caller falls back to the full init path, which rescans plugins
//      and rewrites the file
//
// This function itself must never log and never touch anything besides
// the scopes file (stat + read on file change or after a prior failed read).
int nyako_scope_declared_for(const char* process_name);
__attribute__((visibility("hidden"))) int nyako_scope_declared_for_complete(const char* process_name);

#ifdef __cplusplus
}
#endif
#endif
