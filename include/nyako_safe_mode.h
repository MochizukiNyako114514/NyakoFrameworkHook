#pragma once
#include "nyako_storage_paths.h"
#include <errno.h>
#include <sys/stat.h>

#ifndef NYAKO_SAFE_MODE_FILE
#define NYAKO_SAFE_MODE_FILE NYAKO_CONFIG_DIR "/safe_mode"
#endif
#ifndef NYAKO_SAFE_MODE_PROVIDER_FILE
#define NYAKO_SAFE_MODE_PROVIDER_FILE NYAKO_CONFIG_DIR "/safe_mode_provider"
#endif

// Never cache absence: the boot monitor can publish the marker after this
// process was created. A failed lookup other than ENOENT fails closed for
// external plugins only. Built-in enablement is evaluated before this gate.
static inline bool nyako_safe_mode_active() {
    struct stat st{};
    if (lstat(NYAKO_SAFE_MODE_PROVIDER_FILE, &st) != 0) return false;
    return lstat(NYAKO_SAFE_MODE_FILE, &st) == 0 || errno != ENOENT;
}
