#ifndef NYAKO_PROCESS_IDENTITY_H
#define NYAKO_PROCESS_IDENTITY_H
#include <string.h>

// Complete process names must never be treated as a truncated comm hint.
// The existing nyako_match_package API retains its legacy compatibility ABI.
static inline int nyako_complete_process_matches(const char* process, const char* scope) {
    if (!process || !scope || !*process || !*scope || strchr(scope, '*')) return 0;
    if (!strcmp(scope, "android") || !strcmp(scope, "system_server"))
        return !strcmp(process, "android") || !strcmp(process, "system_server");
    if (!strcmp(scope, "systemui")) scope = "com.android.systemui";
    if (!strcmp(process, scope)) return 1;
    if (strchr(scope, ':')) return 0;
    size_t length = strlen(scope);
    return strlen(process) > length && process[length] == ':' &&
           !strncmp(process, scope, length);
}
#endif
