#ifndef NYAKO_CORE_H
#define NYAKO_CORE_H

#include "nyako_types.h"
#include "nyako_plt.h"
#include <jni.h>
#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct NyakoCore NyakoCore;

NyakoCore* nyako_get_core(void);
void       nyako_core_destroy(NyakoCore* core);
void       nyako_set_jni_env(NyakoCore* core, JNIEnv* env);
JNIEnv*    nyako_get_jni_env(NyakoCore* core);

void* nyako_hook_native(NyakoCore* core, void* target, void* hook_func);
int   nyako_unhook_native(NyakoCore* core, void* target);
void* nyako_find_function(NyakoCore* core, const char* lib_name, const char* symbol);

int   nyako_plt_hook_lib(NyakoCore* core, const char* lib_name,
                          const char* sym_name, void* hook_func,
                          PltHookEntry* out_entry);
int   nyako_plt_unhook_lib(NyakoCore* core, PltHookEntry* entry);

const char* nyako_plugin_get_name_from(void* handle);
uint32_t    nyako_plugin_get_version_from(void* handle);
const char* nyako_plugin_get_scope_from(void* handle);
const char* nyako_plugin_get_desc_from(void* handle);
const char* nyako_plugin_get_api_from(void* handle);

int  nyako_write_toggle_list(NyakoCore* core);
int  nyako_refresh_state(NyakoCore* core);
int  nyako_rescan_plugins(NyakoCore* core);
int  nyako_set_plugin_enabled(NyakoCore* core, const char* name, int enabled);
int  nyako_handle_manager_command(NyakoCore* core, const char* action,
                                  const char* plugin_name,
                                  const char* scope,
                                  const char* path,
                                  int enabled);

int  nyako_load_plugin(NyakoCore* core, const char* path);
int  nyako_unload_plugin(NyakoCore* core, const char* name);
void nyako_list_plugins(NyakoCore* core);
int  nyako_reload_plugin(NyakoCore* core, const char* name);
int  nyako_reload_all_plugins(NyakoCore* core);
int  nyako_hot_load_plugin(NyakoCore* core, const char* path);
int  nyako_hot_unload_plugin(NyakoCore* core, const char* name);

int  nyako_scan_all_plugins(NyakoCore* core);

void nyako_set_current_process_name(NyakoCore* core, const char* process_name);
int  nyako_should_skip_process_name(const char* name);
int  nyako_load_plugins_for_scope(NyakoCore* core, const char* process_name);
__attribute__((visibility("hidden")))
int nyako_load_plugins_for_scope_complete(NyakoCore* core, const char* process_name);

int  nyako_read_toggle_list(NyakoCore* core);

int  nyako_is_plugin_enabled(NyakoCore* core, const char* name);

int  nyako_write_manifest_json(NyakoCore* core);

int  nyako_write_active_status(NyakoCore* core);

int  nyako_get_plugin_records(NyakoCore* core, NyakoPluginRecord* out, int max);

int  nyako_get_plugin_count(NyakoCore* core);

int  nyako_framework_init(NyakoCore* core);
// Legacy explicit command API only. Never called automatically from process
// startup or exec; the manager now persists configuration for scope restart.
int  nyako_try_handle_manager_command_file(NyakoCore* core);

int  nyako_restart_scope(const char* package_name);

int  nyako_restart_zygote(void);

int  nyako_restart_system(void);

#ifdef __cplusplus
}
#endif

#endif
