# 02 插件基础

## 1. 插件是什么

一个插件就是一个 ARM64 共享库：

```text
libNyako_hook_<name>.so
```

它导出 `nyako_plugin_entry(const char* process_name)`，并通常实现：

```c
int nyako_plugin_main(const char* process_name);
```

`NYAKO_PLUGIN_REGISTER()` 会把 `nyako_plugin_entry` 转发到
`nyako_plugin_main`。

插件被核心 `dlopen` 后，**在目标进程的主线程上同步调用**。入口返回 0 表示
“本进程接受这个插件”，返回非 0 表示跳过。

## 2. 最小骨架

`nyako_hello.cpp`：

```cpp
#include "nyako_simple_plugin.h"

NYAKO_PLUGIN_DEFINE("Hello", 1, "com.example.target", "示例插件")

int nyako_plugin_main(const char* process_name) {
    if (!nyako_match_package(process_name, "com.example.target")) return 1;
    // 在这里安装 native hook，或注册 Java 模块
    return 0;
}

NYAKO_PLUGIN_REGISTER()
```

`Android.mk`：

```makefile
LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := Nyako_hook_hello
LOCAL_SRC_FILES := nyako_hello.cpp
LOCAL_C_INCLUDES := $(LOCAL_PATH)/../../include $(LOCAL_PATH)
LOCAL_CPPFLAGS := -std=c++17 -O2 -fvisibility=hidden
LOCAL_LDLIBS := -llog -ldl
LOCAL_SHARED_LIBRARIES := nyako_core
include $(BUILD_SHARED_LIBRARY)
```

- 目录名必须以 `libNyako_` 开头（构建脚本只收集这些目录）
- `LOCAL_MODULE` 建议 `Nyako_hook_<name>`，产物就是 `libNyako_hook_<name>.so`
- `LOCAL_SHARED_LIBRARIES := nyako_core` 由 `jni/Android.mk` 的预编译模块解析

## 3. 元数据与 scope

```c
NYAKO_PLUGIN_DEFINE(name, version, scope, description)
```

实际导出 4 个 getter：

| getter | 用途 |
|---|---|
| `nyako_plugin_get_name` | 管理器显示名 |
| `nyako_plugin_get_version` | 版本号（uint32） |
| `nyako_plugin_get_scope` | 作用域声明 |
| `nyako_plugin_get_desc` | 描述 |

### scope 语法

| 写法 | 含义 |
|---|---|
| `"com.example.app"` | 精确包名；同时匹配它的 `:sub` 子进程 |
| `"com.a.a,com.b.b"` | 多个目标，逗号/空格分隔 |
| `"com.example.app:svc"` | 只匹配该子进程 |
| `"systemui"` | 别名 → `com.android.systemui` |
| `"android"` | 别名 → system_server |
| `"*"` / `""` | **不匹配任何进程**（防止误全局） |

> scope 决定插件被加载进哪个进程。真正安装 Hook 前，插件内部仍应使用
> `nyako_match_package()` 做精确判断。

### 进程名归一

核心优先使用 `/proc/self/cmdline` 的完整包名；某些时机只能拿到 15 字符的
`comm`。`nyako_match_package()` 处理了：

- 完整包名
- `:service` 子进程边界
- 15 字符前缀截断
- 部分 ROM 的 15 字符后缀截断
- 部分 ROM 首字符被吞的 `ystem_server`

系统进程判断用：

```c
nyako_is_system_server(process_name);
```

它接受 `system_server`、`ystem_server`、`android`。

## 4. 生命周期与时机（最重要）

`nyako_plugin_main` 的调用时机通常在进程**极早期**：

| 可以 | 不可以 |
|---|---|
| 进程/包名匹配 | 等待 Application 创建 |
| 安装 native hook | 阻塞主线程、sleep、网络请求 |
| 提交 Java DEX / 注册 package-ready 回调 | 直接调用任意 JNI、拿 AssetManager |
| 调用资源/资产排队 API | 假设返回 0 就代表资源已就绪 |

推荐的 Java Hook 路径：

```c
int nyako_plugin_main(const char* p) {
    return nyako_load_java_module(dex_data, dex_len, "hello",
        (const void*)nyako_plugin_main, "com.example.Entry", nullptr, 0);
}
```

`nyako_load_java_module` 在返回时只是**接受任务**；真正的入口在目标
ClassLoader 就绪事件中执行。

如果需要在 APK/ClassLoader 就绪时扫描 APK，使用：

```c
static void on_ready(JNIEnv* env, jobject loader, const char* source_dir, void* user) {
    // source_dir 来自 ApplicationInfo.sourceDir；system_server 为空
    // 这里可以同步提交规则，但不要 sleep/等待主线程
}
// 入口中：
nyako_when_package_ready(on_ready, nullptr);
```

`env`、局部引用、`source_dir` 仅在回调内有效；跨调用保存要建 GlobalRef。

## 5. 零足迹门禁

框架在进程启动时先检查 scope 声明缓存：

- 明确不匹配 → 不扫描插件、不初始化 JNI、不打日志
- 匹配 → 才进入框架初始化

因此：

- 插件代码只会在声明过的进程里执行
- 不要在入口之外做与进程匹配无关的副作用
- 插件日志也只会出现在目标进程

白名单（`/data/local/nyako/state/whitelist`）是注入级过滤器：文件存在时，
只有列出的进程会激活框架。安全模式会禁用外置插件。

## 6. 目录布局

```text
plugins/libNyako_myfix/
├── Android.mk
├── nyako_myfix.c(.cpp)
├── dex/                      可选：Java/Kotlin 源码 → 内嵌 DEX
│   ├── com/example/Hooks.java
│   ├── com/nyako/NyakoBridge.java     调原方法桥（需要时从 common 复制）
│   └── com/nyako/NyakoDexScan.java    Java 侧 dex 扫描（需要时复制）
├── src/                      可选：额外业务 DEX → <business>_dex.h
├── assets/                   可选：内嵌资产 → <stem>_asset.h
├── assets/zip/<stem>/        可选：多文件打包 → <stem>.zip → <stem>_asset.h
├── res/*.apk                 可选：资源 APK → <stem>_res.h
└── <id>.conf                 可选：管理器配置
```

## 7. 命名规则

| 名称 | 规则 |
|---|---|
| 插件目录 | `plugins/libNyako_*` |
| `LOCAL_MODULE` | `Nyako_hook_*` |
| 产物 | `libNyako_hook_*.so` |
| 内嵌 DEX 符号 | 目录名去 `lib` 转小写 + `_plugin_dex` |
| 额外 DEX 符号 | `<business>_dex_data/_len` |
| 资源 APK 符号 | `<stem>_res_data/_len` |
| 资产符号 | `<stem>_asset_data/_len` |
| 导出符号 | `-fvisibility=hidden` 下必须用 `NYAKO_EXPORT`（宏已包含） |

示例：目录 `libNyako_example_hello` → DEX 符号
`nyako_example_hello_plugin_dex_data` / `_len`。

## 8. 卸载语义

可以可选实现：

```c
int nyako_plugin_unload(void);
```

但**装了任何 Hook 就不要实现**。Hook 的卸载要求目标在卸载瞬间无并发调用，
管理器对已装 Hook 的插件会拒绝卸载。标准卸载方式是：

1. 管理器移除模块
2. 重启目标作用域 / 重启设备

## 9. 配置与总开关

模块总开关由管理器保存在启用清单中。插件自己的功能开关写在 `.conf` 里，
由插件代码主动读取（Java 用 `ModuleConfig`，native 可以自己读文件）。
只写配置而不读取，不会自动改变任何行为。

详细 conf 格式见 [08-config-and-packaging.md](08-config-and-packaging.md)。
