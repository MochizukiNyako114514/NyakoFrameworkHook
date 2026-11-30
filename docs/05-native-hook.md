# 05 Native Hook

公共头文件：

```c
#include "nyako_simple_plugin.h"   // nyako_hook_plt / nyako_hook_inline
#include "nyako_enhanced_api.h"    // 符号/偏移/延迟/特征/JNI/前后回调
#include "nyako_dexscan.h"         // dex 扫描
```

## 1. PLT / GOT Hook

```c
int nyako_hook_plt(const char* lib_name, const char* symbol,
                   void* hook_func, void** orig_func);
```

- 改写**指定库**的 GOT 表槽位
- `nyako_hook_plt("libc.so", "open", ...)` 钩的是“别人调用 libc 的入口”，
  libc 内部对自己的调用不走自己的 GOT
- 想拦截某个 APP 的调用，通常传该 APP 的 `.so` 名
- 对静态链接符号、linker 内部路径无效

示例：

```c
static int (*g_orig_open)(const char*, int, ...);

static int my_open(const char* path, int flags, ...) {
    // 读取可变参数
    mode_t mode = 0;
    if (flags & (O_CREAT | O_TMPFILE)) {
        va_list ap; va_start(ap, flags);
        mode = (mode_t)va_arg(ap, int);
        va_end(ap);
    }
    return g_orig_open(path, flags, mode);
}

int nyako_plugin_main(const char* p) {
    return nyako_hook_plt("libxxx.so", "open",
                          (void*)my_open, (void**)&g_orig_open);
}
```

## 2. Inline Hook

```c
int nyako_hook_inline(void* target_addr, void* hook_func, void** orig_func);
```

- 按函数绝对地址改写前几条指令（ARM64，PAC 兼容）
- 能拦截进程内所有调用，包括 `libart.so` 内部函数
- `hook_func` 的签名必须与原函数**完全一致**
- `orig_func` 返回跳板，必须通过它调用原函数

示例：

```c
#include <dlfcn.h>

static int (*g_original_open)(const char*, int, ...);

static int hook_open(const char* path, int flags, ...) {
    // ...
    return g_original_open(path, flags, mode);
}

int nyako_plugin_main(const char* p) {
    void* target = dlsym(RTLD_DEFAULT, "open");
    return nyako_hook_inline(target, (void*)hook_open,
                             (void**)&g_original_open);
}
```

完整可编译示例：`plugins/libNyako_example_native/`。

## 3. 按符号 / 偏移 / 延迟 Hook

`nyako_enhanced_api.h`：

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

- `*_when_loaded`：库还没加载时先登记，`dlopen` 后自动补挂
- 适用于目标库由 APP 延迟加载、或需要 hook vendor 库的场景
- 延迟 hook 是异步补挂，不要假设登记后立刻生效

## 4. 特征码 / 指令搜索

```c
NyakoBytePattern* nyako_pattern_create(const char* pattern_str);
void nyako_pattern_destroy(NyakoBytePattern* pattern);

void* nyako_find_by_pattern(const char* lib_name,
                            uintptr_t start_offset, uintptr_t end_offset,
                            const NyakoBytePattern* pattern);

int nyako_find_by_pattern_all(const NyakoBytePattern* pattern,
                              void** out_addresses, int max_count);
```

模式格式：

```text
"48 8B ?? C3"
```

`??` 表示任意字节。

ARM64 指令形态：

```c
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

典型流程：

1. 用 `nyako_find_by_pattern` 找到函数起始/特征位置
2. 用 `nyako_hook_inline` 安装 hook
3. 用偏移/符号 API 做 OTA 兼容

## 5. JNI 函数表 Hook

`JNINativeInterface` 函数表是进程内所有 `JNIEnv` 共享的一张表。改写槽位会拦截
**整个进程**的 JNI 调用，包括框架自身。

```c
typedef void (*NyakoJniFilterCallback)(const char* function_name,
                                       const char* arg0,
                                       const char* arg1,
                                       void* user_data);

typedef struct {
    const char* function_name;        // 见 nyako_jni_hookable_functions()
    const char* match_pattern;        // 子串匹配主字符串参数；NULL=全部
    NyakoJniFilterCallback callback;  // 可为 NULL，只做阻断
    void* user_data;
    int block;                        // 非 0：跳过原函数
} NyakoJniFilter;

int nyako_hook_jni_function(const NyakoJniFilter* filter);
int nyako_unhook_jni_function(const char* function_name);
const char* const* nyako_jni_hookable_functions(int* count);
```

当前支持：

| 函数 | arg0 | block 语义 |
|---|---|---|
| `FindClass` | 类名 | NULL + `NoClassDefFoundError` |
| `GetMethodID` / `GetStaticMethodID` | 方法名（arg1=签名） | NULL + `NoSuchMethodError` |
| `GetFieldID` / `GetStaticFieldID` | 字段名（arg1=签名） | NULL + `NoSuchFieldError` |
| `GetStringUTFChars` | 字符串内容 | NULL + `OutOfMemoryError` |
| `NewStringUTF` | 内容 | NULL + `OutOfMemoryError` |
| `ReleaseStringUTFChars` | chars 内容 | 不执行原操作 |
| `NewGlobalRef` | 无（pattern 必须 NULL） | NULL |
| `DeleteGlobalRef` | 无（pattern 必须 NULL） | 不执行原操作 |

注意：

- `GetStringUTFChars` 的 `arg0` 在回调返回后立即释放，需要就复制
- 回调在框架内部锁之外执行，可以正常调 JNI/本模块 API
- 触发器写得太宽会连框架自己的安装流程一起拦
- `nyako_unhook_jni_function(NULL)` 移除全部并恢复函数表

### RegisterNatives 专项

```c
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

用于观察/阻断 native 方法注册，按类名+方法名 pattern 匹配。

## 6. Before/After C 回调

适合纯 native 插件实现“调原方法前后”的语义。

前提：插件 DEX 里必须有 `com.nyako.NyakoBridge`（从 `plugins/common/` 复制），
分发器就是这个 Java 类的方法。没有它安装失败返回 -1。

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

硬约束（违反时安装失败）：

- 目标参数与返回必须全是引用类型
- 参数个数 ≤ 3

全签名场景（含基本类型）改用 `NyakoRule + NyakoBridge`。

语义：

- 回调在调用线程同步执行
- `ctx->args` 改参后调原 = 改参
- `ctx->skip_original = true` 短路
- `before` 里填 `ctx->result->l` 可作为返回值
- 原方法异常保持 pending 透传

## 7. 调试符号

```c
int nyako_parse_gnu_debugdata(const char* lib_path);
void* nyako_find_debug_symbol(const char* lib_name, const char* symbol_name);
int nyako_list_debug_symbols(const char* lib_name,
                             NyakoDebugSymbol* out_array, int max_count);
int nyako_search_debug_symbols(const char* lib_name, const char* pattern,
                               NyakoDebugSymbol* out_array, int max_count);
int nyako_preload_art_symbols(void);
int nyako_load_symbol_file(const char* symbol_file);
```

- `.gnu_debugdata` 需要设备上有 `xz` 命令；缺失时返回 -1
- `nyako_find_debug_symbol` 返回相对模块基址的虚拟地址，调用方自行加基址
- `nyako_preload_art_symbols` 优先解析 `/apex/com.android.art/lib64/libart.so`

## 8. Hook 状态与统计

```c
int nyako_query_hook_status(void* address, NyakoHookInfo* info);
int nyako_list_hooks(NyakoHookInfo* out_array, int max_count);
int nyako_get_hook_statistics(NyakoHookStats* stats);
```

`NyakoHookInfo` 包含地址、状态、原始函数、跳板、类型（`plt`/`inline`/`java`）、
安装时间、命中次数。

## 9. 建议

- 入口只做轻量注册；耗时扫描放到 package-ready 回调
- hook 函数必须保持原签名；varargs 函数要正确读取 `va_list`
- 不要 hook 自己正在使用的内存分配/日志路径，避免递归
- 安装失败时打印明确日志，不要静默返回成功
- 卸载 Hook 前确认没有并发调用；通常直接重启作用域更安全
