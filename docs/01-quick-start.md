# 01 快速开始

## 1. 这个开发包提供什么

```text
include/                      公共 C/C++ 头文件
prebuilt/arm64-v8a/
  libnyako_core.so            预编译核心（唯一核心产物）
prebuilt/nyako-api.jar        编译期 Java API
plugins/                      示例插件
docs/                         文档
scripts/                      构建脚本
jni/                          插件 ndk-build 配置
```

你**不需要**编译核心。`jni/Android.mk` 已经把 `prebuilt/arm64-v8a/libnyako_core.so`
声明为预编译共享库 `nyako_core`，插件通过 `LOCAL_SHARED_LIBRARIES := nyako_core`
链接即可。

## 2. 环境要求

| 组件 | 要求 | 说明 |
|---|---|---|
| Windows PowerShell | 5.1+ | 构建脚本为 `.ps1` |
| Android NDK | r29 推荐 | 需要 `ndk-build`；脚本自动探测 |
| Android SDK | 有 `platforms/android-*/android.jar` | Java 编译与 d8 |
| JDK | 11+ | `javac` / `java` / `jar` |

脚本按以下顺序探测 NDK：

1. `ANDROID_NDK_HOME`
2. `ANDROID_NDK_ROOT`
3. `ANDROID_NDK`
4. Android SDK 的 `ndk/` 子目录（`%LOCALAPPDATA%\Android\Sdk\ndk`、`C:\Android\Sdk\ndk`、`D:\Android\Sdk\ndk`）
5. `C:\Android\ndk`、`D:\Android\ndk`，以及 `C:\`、`D:\` 根目录下的 `android-ndk-r*`

SDK 会探测 `ANDROID_SDK_ROOT`、`ANDROID_HOME`、`%LOCALAPPDATA%\Android\Sdk`、
`C:\Android\Sdk`、`D:\Android\Sdk`，以及常见的 `D:\SDK`。

也可以显式传入：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build_plugin.ps1 hello `
  -NdkPath  'C:\path\to\android-ndk' `
  -SdkPath  'C:\path\to\android-sdk' `
  -JavaHome 'C:\path\to\jdk'
```

## 3. 构建单个插件

以 `hello` 为例：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build_plugin.ps1 hello
```

脚本会做三件事：

1. 扫描插件目录：
   - `dex/*.java|*.kt` → `plugin_dex.h`
   - `src/*.java|*.kt` → `<business>_dex.h`
   - 根目录/`res/` 下的 `*.apk` → `<stem>_res.h`
   - `assets/*` → `<stem>_asset.h`
   - `assets/zip/<stem>/**` → `<stem>.zip` → `<stem>_asset.h`
2. `ndk-build` 只编译该插件的 `LOCAL_MODULE`
3. 把 `libs/arm64-v8a/lib<LOCAL_MODULE>.so` 收集到
   `output/system/lib64/`

产物示例：

```text
output/system/lib64/libNyako_hook_hello.so
```

脚本会自动覆盖同名产物，不再生成带时间戳的副本。

## 4. 构建全部示例

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1
```

它会遍历 `plugins/libNyako_*/Android.mk`，逐个调用 `build_plugin.ps1`。

## 5. 打包成管理器可安装的 ZIP

规则：**恰好一个 ARM64 SO + 一个可解析的 conf**，放在 ZIP 根目录或同一个一级
目录中。

```text
hello.zip
├── libNyako_hook_hello.so
└── hello.conf
```

- SO 名必须匹配 `libNyako_hook_*.so`
- conf 推荐命名为 `<id>.conf`，`id` 必须与 `nyako.conf` 内的 `id=` 和
  `nyako_load_java_module` 的 module_id 一致
- 不要放核心、app_process64、APK、脚本或散装资源

安装后路径：

```text
/data/local/nyako/modules/hello/
├── libNyako_hook_hello.so
└── hello.conf
```

## 6. 安装与生效

1. 打开 `tools/NyakoManager.apk`
2. 点击“＋”安装 ZIP
3. 核对模块名、scope、功能开关
4. **强停并重启目标 APP**（系统作用域需要完整重启设备）
5. 观察 logcat：

```bash
adb logcat -c
adb logcat -s NyakoFrameworkHook Nyako NyakoZ NyakoRuntime NyakoRes NyakoBridge NyakoAPI
```

核心启动日志：

```text
NyakoFrameworkHook: init start
NyakoFrameworkHook: Loaded 0 built-in plugin(s), 1 external plugin(s)!
NyakoFrameworkHook: Author: Nyako_desu
NyakoFrameworkHook: thanks: pencil_QwQ,Maga_king,kylen,TUSB
NyakoFrameworkHook: Public Edition!
NyakoFrameworkHook: Strictly prohibited for paid firmware use!
NyakoFrameworkHook: Hello!
```

随后应看到插件加载：

```text
Nyako:   plugin 'Hello' LOADED for scope 'com.example.target'
NyakoZ: Loaded 1 plugins for process 'com.example.target'
```

Java 入口与 Hook：

```text
NyakoRuntime: ...
NyakoBridge: bridge bound
NyakoRuntime: installed slot=0 ...
```

## 7. 第一次验收清单

- [ ] 目标进程的启动日志出现 `NyakoFrameworkHook: init start`
- [ ] `plugin '...' LOADED` 出现
- [ ] 目标 APP 的包名与 `NYAKO_PLUGIN_DEFINE` / conf 完全一致
- [ ] Java Hook 日志出现 `installed slot=...` 或回调执行日志
- [ ] 关闭模块总开关并重启作用域后恢复原行为
- [ ] 强停重开多次仍生效

## 8. 常见“构建成功但没效果”

| 现象 | 优先检查 |
|---|---|
| 没有任何 Nyako 日志 | scope 不匹配；目标进程没被声明；白名单/安全模式 |
| `LOADED` 但没有 Java 日志 | DEX 入口类名错误；目标类在宿主中不存在 |
| `ClassNotFoundException` | 用错 ClassLoader；类名/包名错误 |
| `pending ... no compatible declared method` | 方法签名/静态性/参数类型不匹配 |
| 资源注入无效果 | 返回 0 只是排队；看 `NyakoRes`；PREPEND 的 ID 未对齐 |

详见 [09-debugging.md](09-debugging.md)。
