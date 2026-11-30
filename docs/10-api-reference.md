# 10 API 速查

> 头文件在 `include/`。所有 C 接口均为 `extern "C"`，C++ 插件可直接调用。

---

## A. 插件入口与元数据（nyako_simple_plugin.h）

```c
int nyako_plugin_main(const char* process_name);

#define NYAKO_EXPORT ...
#define NYAKO_PLUGIN_DEFINE(name, version, scope, desc)
#define NYAKO_PLUGIN_REGISTER()
#define PLUGIN_LOG(tag, ...)
```

### 进程匹配

```c
int nyako_is_process(const char* process_name, const char* pattern);
int nyako_match_package(const char* process_name, const char* package);
int nyako_is_system_server(const char* process_name);
int nyako_match_scope(const char* process_name, const char* scope);
```

- `nyako_match_package`：精确包名/`:svc`/15 字符截断/首字符被吞兼容
- `nyako_is_system_server`：`system_server` / `ystem_server` / `android`
- `nyako_is_process` / `nyako_match_scope`：旧版子串匹配，不推荐新代码

---

## B. Native Hook

### 基础

```c
int nyako_hook_plt(const char* lib_name, const char* symbol,
                   void* hook_func, void** orig_func);

int nyako_hook_inline(void* target_addr, void* hook_func, void** orig_func);

JNIEnv* nyako_get_jnienv(void);
```

### PLT 低层（nyako_plt.h）

```c
typedef struct {
    void* got_addr;
    void* orig_value;
    void* hook_func;
    char  lib_name[128];
    char  sym_name[128];
} PltHookEntry;

int   nyako_plt_hook(const char* lib_name, const char* sym_name,
                     void* hook_func, PltHookEntry* out_entry);
int   nyako_plt_unhook(PltHookEntry* entry);
void* nyako_plt_find_symbol(const char* lib_name, const char* sym_name);
```

### 增强（nyako_enhanced_api.h）

```c
int nyako_hook_inline_symbol(const char* lib_name, const char* symbol,
                             void* hook_func, void** orig_func);

int nyako_hook_inline_offset(const char* lib_name, uintptr_t offset,
                             void* hook_func, void** orig_func);

int nyako_hook_when_loaded(const char* lib_name, const char* symbol,
                           void* hook_func, void** orig_func);

int nyako_hook_offset_when_loaded(const char* lib_name, uintptr_t offset,
                                  void* hook_func, void** orig_func);
```

### 特征码

```c
typedef struct {
    uint8_t* pattern;
    char*    mask;      // 'x' 精确，'?' 任意
    size_t   length;
} NyakoBytePattern;

NyakoBytePattern* nyako_pattern_create(const char* pattern_str);
void              nyako_pattern_destroy(NyakoBytePattern* pattern);

void* nyako_find_by_pattern(const char* lib_name,
                            uintptr_t start_offset, uintptr_t end_offset,
                            const NyakoBytePattern* pattern);

int nyako_find_by_pattern_all(const NyakoBytePattern* pattern,
                              void** out_addresses, int max_count);

typedef enum {
    NYAKO_ARM64_RET,
    NYAKO_ARM64_BR,
    NYAKO_ARM64_BLR,
    NYAKO_ARM64_MOV_X0,
    NYAKO_ARM64_LDR_X0,
} NyakoArm64Pattern;

void* nyako_find_arm64_instruction(const char* lib_name,
                                   NyakoArm64Pattern type,
                                   uintptr_t start_offset,
                                   uintptr_t end_offset);
```

---

## C. JNI / RegisterNatives

```c
typedef void (*NyakoJniFilterCallback)(const char* function_name,
                                       const char* arg0,
                                       const char* arg1,
                                       void* user_data);

typedef struct {
    const char* function_name;
    const char* match_pattern;
    NyakoJniFilterCallback callback;
    void* user_data;
    int block;
} NyakoJniFilter;

int nyako_hook_jni_function(const NyakoJniFilter* filter);
int nyako_unhook_jni_function(const char* function_name);
const char* const* nyako_jni_hookable_functions(int* count);
```

```c
typedef jint (*RegisterNativesCallback)(JNIEnv* env, jclass clazz,
                                        const JNINativeMethod* methods,
                                        jint nMethods, void* user_data);

typedef struct {
    const char* class_pattern;
    const char* method_pattern;
    RegisterNativesCallback callback;
    void* user_data;
    bool block_registration;
} RegisterNativesFilter;

int nyako_intercept_register_natives(const RegisterNativesFilter* filter);
int nyako_remove_register_natives_filter(RegisterNativesFilter* filter);
int nyako_remove_register_natives_intercept(void);
```

---

## D. 前后回调（C）

```c
typedef struct {
    jvalue* args;
    int     arg_count;
    jvalue* result;
    jobject thiz;
    jmethodID method;
    void*   user_data;
    bool    skip_original;
} NyakoHookContext;

typedef void (*NyakoHookCallback)(NyakoHookContext* ctx);
typedef void* NyakoMethodHook;

int nyako_install_method_hook_ex(JNIEnv* env, jclass target_class,
                                 const char* method_name, const char* signature,
                                 NyakoHookCallback before_cb,
                                 NyakoHookCallback after_cb,
                                 void* user_data,
                                 NyakoMethodHook** out_hook);

int nyako_uninstall_method_hook(NyakoMethodHook* hook);

jvalue nyako_call_original_method(NyakoMethodHook* hook,
                                  jobject thiz, jvalue* args);
```

约束：目标参数/返回全为引用类型，参数个数 ≤ 3，且 DEX 内需有
`com.nyako.NyakoBridge`。

---

## E. Java 规则

```c
typedef enum {
    NYAKO_OP_REPLACE_METHOD       = 0,
    NYAKO_OP_REPLACE_CLASS        = 1,
    NYAKO_OP_REPLACE_METHOD_LOOSE = 2,
} NyakoOp;

typedef struct {
    int         op;
    const char* target_class;
    const char* hook_class;
    const char* method;
    const char* hook_sig;
} NyakoRule;

int nyako_install(const char* dex_path, const NyakoRule* rules, int n);

int nyako_install_dex_data(const unsigned char* dex_data, unsigned int dex_len,
                           const NyakoRule* rules, int n);
```

### 包就绪事件

```c
typedef void (*NyakoPackageReadyCallback)(JNIEnv* env, jobject class_loader,
                                          const char* source_dir,
                                          void* user_data);

int nyako_when_package_ready(NyakoPackageReadyCallback callback,
                             void* user_data);
```

---

## F. 模块加载 / JNI 绑定

```c
typedef struct {
    const char*          name;
    const unsigned char* data;
    unsigned int         len;
} NyakoAsset;

int nyako_load_java_module(const unsigned char* dex, unsigned int length,
                           const char* module_id, const void* so_anchor,
                           const char* entry_class,
                           const NyakoAsset* assets, int asset_count);

typedef struct {
    const char* class_name;   // 点分
    const char* method_name;
    const char* signature;    // JNI 描述符
    void*       function;
} NyakoModuleNativeMethod;

int nyako_load_java_module_ex(const unsigned char* dex, unsigned int length,
                              const char* module_id, const void* so_anchor,
                              const char* entry_class,
                              const NyakoAsset* assets, int asset_count,
                              const NyakoModuleNativeMethod* methods,
                              int method_count);
```

- `module_id` 必须与 conf `id`、安装目录一致
- `so_anchor` 指向本 SO 内函数
- 返回 0 = 已排队/接受
- `_ex` 在入口构造前完成 native 绑定；不执行 `JNI_OnLoad`

---

## G. 资源与资产

```c
#define NYAKO_RES_APPEND   0
#define NYAKO_RES_PREPEND  1

int nyako_inject_resource_apk(const char* apk_path, int flags);
int nyako_inject_resource_data(const unsigned char* apk_data,
                               unsigned int apk_len, int flags);

int nyako_materialize_assets(const NyakoAsset* assets, int n);
```

- 均为异步排队；返回 0 只代表接受
- 资源结果看 `NyakoRes`
- `PREPEND` 需 API 28+，否则回退 APPEND

---

## H. dex 扫描（nyako_dexscan.h）

```c
typedef struct {
    const char* class_name;
    const char* method_name;
    const char* marker;
    const char* package_prefix;
    int         param_count;   // -1 = 不限；memset 默认 0 = 只匹配零参数
    const char* return_type;
} NyakoDexQuery;

typedef struct {
    char clazz[256];
    char method[128];
    char sig[256];
} NyakoDexMatch;

int nyako_dex_find_method(const char* apk_path, const NyakoDexQuery* q,
                          NyakoDexMatch* out, int max_matches);
```

Java 侧：

```java
// 复制 plugins/common/NyakoDexScan.java 到插件 dex/
String[] NyakoDexScan.findMethod(String apk, String clazz, String method,
        String marker, String pkgPrefix, int paramCount,
        String returnType, int max);
```

返回 `null` 未命中；命中 `[0]=类名`、`[1]=方法名`、`[2]=签名`。

---

## I. Hook 状态 / JIT

```c
typedef enum {
    NYAKO_JIT_NONE = 0,
    NYAKO_JIT_BASELINE = 1,
    NYAKO_JIT_OPTIMIZED = 2,
} NyakoJitMode;

int nyako_set_method_jit_mode(jmethodID method, NyakoJitMode mode);
int nyako_deoptimize_method(jmethodID method);
int nyako_deoptimize_method_ex(JNIEnv* env, jmethodID method, bool clear_cache);
int nyako_clear_jit_cache(void);
```

```c
typedef enum {
    NYAKO_HOOK_STATUS_NONE = 0,
    NYAKO_HOOK_STATUS_ACTIVE = 1,
    NYAKO_HOOK_STATUS_DISABLED = 2,
    NYAKO_HOOK_STATUS_ERROR = 3,
} NyakoHookStatus;

typedef struct {
    void* address;
    NyakoHookStatus status;
    void* original;
    void* trampoline;
    const char* type;      // "plt" / "inline" / "java"
    uint64_t install_time;
    uint32_t hit_count;
} NyakoHookInfo;

int nyako_query_hook_status(void* address, NyakoHookInfo* info);
int nyako_list_hooks(NyakoHookInfo* out_array, int max_count);

typedef struct {
    int total_hooks;
    int plt_hooks;
    int inline_hooks;
    int java_hooks;
    int active_hooks;
    int failed_hooks;
} NyakoHookStats;

int nyako_get_hook_statistics(NyakoHookStats* stats);
```

---

## J. 进程匹配增强

```c
typedef enum {
    NYAKO_MATCH_EXACT = 0,
    NYAKO_MATCH_PREFIX,
    NYAKO_MATCH_SUFFIX,
    NYAKO_MATCH_CONTAINS,
    NYAKO_MATCH_WILDCARD,
    NYAKO_MATCH_REGEX,
} NyakoMatchMode;

bool nyako_match_process(const char* process_name, const char* pattern,
                         NyakoMatchMode mode);

bool nyako_match_package_exact(const char* process_name, const char* package);
```

---

## K. 调试符号

```c
typedef struct {
    char name[256];
    uintptr_t offset;
    size_t size;
    uint8_t type;
    uint8_t bind;
} NyakoDebugSymbol;

int   nyako_parse_gnu_debugdata(const char* lib_path);
void* nyako_find_debug_symbol(const char* lib_name, const char* symbol_name);
int   nyako_list_debug_symbols(const char* lib_name,
                               NyakoDebugSymbol* out_array, int max_count);
int   nyako_search_debug_symbols(const char* lib_name, const char* pattern,
                                 NyakoDebugSymbol* out_array, int max_count);
int   nyako_preload_art_symbols(void);
int   nyako_load_symbol_file(const char* symbol_file);
```

---

## L. Java API（com.nyako.api）

### NyakoModule

```java
public interface NyakoModule {
    void onPackageReady(ModuleContext context) throws Throwable;
}
```

### ModuleContext

```java
public final class ModuleContext {
    public final String moduleId, moduleDirectory;
    public final String packageName, processName, sourceDir;
    public final ClassLoader classLoader;
    public final ModuleConfig config;

    public HookHandle hookOnce(String id, Executable target,
                               int priority, HookCallback cb) throws Throwable;
    public HookHandle hook(String id, Executable target,
                           int priority, HookCallback cb) throws Throwable;
    public Object invokeOriginal(Executable target, Object receiver,
                                 Object... args) throws Throwable;
    public boolean deoptimize(Method target) throws Throwable;
    public void setStaticField(Field field, Object value)
            throws IllegalAccessException;
    public ByteBuffer resource(String name) throws IOException;
    public File materialize(Context app, String name, boolean shared)
            throws IOException;
}
```

### HookCallback / HookCall

```java
public abstract class HookCallback {
    public void before(HookCall call) throws Throwable {}
    public void after(HookCall call) throws Throwable {}
}

public final class HookCall {
    public final Executable member;
    public final Object receiver;
    public final Object[] arguments;
    public Object getResult();
    public Throwable getThrowable();
    public boolean hasThrowable();
    public boolean isSkipped();
    public void resetOutcome();
    public void setResult(Object value);
    public void setThrowable(Throwable value);
}
```

### HookHandle / ModuleConfig

```java
public interface HookHandle extends AutoCloseable {
    @Override void close();
}

public final class ModuleConfig {
    public Map<String, String> snapshot() throws IOException;
    public static Map<String, String> parse(String text) throws IOException;
    public static boolean bool(Map<String, String> values,
                               String key, boolean fallback) throws IOException;
}
```

---

## M. 框架管理 API（一般插件不需要）

`include/nyako_core.h` 还暴露了插件管理/状态接口：

```c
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

int   nyako_load_plugin(NyakoCore* core, const char* path);
int   nyako_unload_plugin(NyakoCore* core, const char* name);
void  nyako_list_plugins(NyakoCore* core);
int   nyako_reload_plugin(NyakoCore* core, const char* name);
int   nyako_reload_all_plugins(NyakoCore* core);
int   nyako_hot_load_plugin(NyakoCore* core, const char* path);
int   nyako_hot_unload_plugin(NyakoCore* core, const char* name);

int   nyako_scan_all_plugins(NyakoCore* core);
int   nyako_load_plugins_for_scope(NyakoCore* core, const char* process_name);
int   nyako_framework_init(NyakoCore* core);

int   nyako_restart_scope(const char* package_name);
int   nyako_restart_zygote(void);
int   nyako_restart_system(void);
```

这些接口主要用于核心自身/管理器兼容；插件开发通常只需要
`nyako_simple_plugin.h`、`nyako_enhanced_api.h`、`nyako_dexscan.h`。
