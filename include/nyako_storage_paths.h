#ifndef NYAKO_STORAGE_PATHS_H
#define NYAKO_STORAGE_PATHS_H

// Persistent payloads are root-owned; only runtime state is shared with the
// injected processes. Keep these paths in sync with the manager.
#define NYAKO_PLUGIN_DIR "/data/local/nyako"
#define NYAKO_STATE_DIR  NYAKO_PLUGIN_DIR "/state"
#define NYAKO_CONFIG_DIR NYAKO_PLUGIN_DIR "/config"
#define NYAKO_MODULES_DIR NYAKO_PLUGIN_DIR "/modules"

// Built-in plugin directory. Overridable before this header is included
// (host tests point it at a fixture directory). Built-in plugins must not
// depend on /data freshness: the scope gate and the manifest fast path
// fingerprint this directory and force a rescan when the set changes.
#ifndef NYAKO_SYSTEM_LIB64
#define NYAKO_SYSTEM_LIB64 "/system/lib64"
#endif

#endif
