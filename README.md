<div align="center">

# NyakoFrameworkHook

**Android arm64 插件化 Hook 框架开发包**

公共头文件 · 预编译核心 · 示例插件 · 完整文档

![Platform](https://img.shields.io/badge/Platform-Android%20arm64--v8a-3DDC84?logo=android&logoColor=white)
![NDK](https://img.shields.io/badge/NDK-r29-3DDC84)
![Java](https://img.shields.io/badge/Java-11%2B-orange)
![Edition](https://img.shields.io/badge/Edition-Public-blue)

**Public Edition · 严格禁止用于付费固件**

</div>

---

## 简介

NyakoFrameworkHook 是一个面向 Android arm64 的插件化 Hook 框架开发包。

本仓库**不包含核心源码**。核心以预编译产物 `prebuilt/arm64-v8a/libnyako_core.so`
提供；开发者使用公共头文件、`prebuilt/nyako-api.jar`、示例插件和文档，编写自己的
`libNyako_hook_*.so` 插件。

适合以下场景：

- Java 方法 Hook、前后回调、调用原方法
- Native PLT / inline Hook
- 资源注入与同名资源替换
- 内嵌音频、图片、`.so` 等资产
- dex 方法扫描、OTA / 混淆兜底
- 按包名/进程精确挂载插件

> 本仓库不提供预编译 `app_process64`。ROM 集成者需要基于目标 ROM 自带的
> `app_process64`，自行加入 `libnyako_core.so` 的 `DT_NEEDED`。

---

## 特性

| 能力 | 说明 |
|---|---|
| Java Hook | `NyakoModule` / `ModuleContext` / before-after 回调 / 调用原方法 |
| 规则替换 | `NyakoRule`、精确替换、宽松匹配、整类替换、`NyakoBridge` |
| Native Hook | PLT/GOT、inline、按符号/偏移、延迟 Hook、特征码扫描 |
| JNI 拦截 | JNI 函数表 Hook、`RegisterNatives` 观察/阻断 |
| 资源注入 | `APPEND` 新增、`PREPEND` 覆盖，支持内嵌资源 APK |
| 内嵌资产 | 音频、图片、`.so`、数据文件，运行期落盘 |
| dex 扫描 | C / Java 双接口，支持字符串指纹定位 |
| 配置管理 | `.conf` 业务开关、子页面、ZIP 安装 |
| 作用域门禁 | 只进入显式声明的包/进程，减少无关注入 |

---

## 仓库结构

```text
Nyako_Hook_Public/
├── include/                     公共 C/C++ 头文件
├── prebuilt/
│   ├── arm64-v8a/
│   │   └── libnyako_core.so     预编译核心（唯一核心产物）
│   └── nyako-api.jar            编译期 Java API
├── plugins/
│   ├── common/                  NyakoBridge / NyakoDexScan
│   ├── libNyako_example_hello/  最小 Java Hook 示例
│   ├── libNyako_example_native/ Native inline hook 示例
│   └── libNyako_example_resource/ 资源注入示例
├── docs/                        开发文档
├── scripts/
│   ├── build.ps1                构建全部示例插件
│   └── build_plugin.ps1         构建单个插件
├── jni/                         预编译核心 + 插件自动发现
├── selinux/                     ROM 集成参考规则
├── licenses/                    第三方许可证
└── tools/
    └── NyakoManager.apk         预编译管理器
```

---

## 快速开始

### 环境要求

| 组件 | 要求 |
|---|---|
| 系统 | Windows + PowerShell 5.1+ |
| Android NDK | 推荐 r29，脚本自动探测 |
| Android SDK | 需要 `platforms/android-*/android.jar` 与 `build-tools/*/lib/d8.jar` |
| JDK | 11+ |

### 构建单个示例

```powershell
# 仓库根目录
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build_plugin.ps1 hello
```

工具链不在默认位置时：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build_plugin.ps1 hello `
  -NdkPath  '<NDK 路径>' `
  -SdkPath  '<SDK 路径>' `
  -JavaHome '<JDK 路径>'
```

产物：

```text
output/system/lib64/libNyako_hook_hello.so
```

### 构建全部示例

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1
```

### 打包安装

管理器只接受 ZIP，包内必须恰好包含一个 ARM64 SO 和一个 conf：

```text
hello.zip
├── libNyako_hook_hello.so
└── hello.conf
```

通过 `tools/NyakoManager.apk` 安装后，模块位于：

```text
/data/local/nyako/modules/hello/
```

安装/修改后需要**重启目标作用域**；系统作用域需要完整重启设备。

---

## 示例插件

| 示例 | 内容 |
|---|---|
| [libNyako_example_hello](plugins/libNyako_example_hello/README.md) | 最小 Java Hook：替换方法返回值 |
| [libNyako_example_native](plugins/libNyako_example_native/README.md) | Native inline hook：拦截 libc `open()` |
| [libNyako_example_resource](plugins/libNyako_example_resource/README.md) | 资源注入：string / color / drawable |

---

## 启动日志

核心在目标进程首次初始化时输出（logcat tag：`NyakoFrameworkHook`）：

```text
NyakoFrameworkHook: init start
NyakoFrameworkHook: Loaded x built-in plugin(s), x external plugin(s)!
NyakoFrameworkHook: Author: Nyako_desu
NyakoFrameworkHook: thanks: pencil_QwQ,Maga_king,kylen,TUSB
NyakoFrameworkHook: Public Edition!
NyakoFrameworkHook: Strictly prohibited for paid firmware use!
NyakoFrameworkHook: Hello!
```

查看日志：

```bash
adb logcat -s NyakoFrameworkHook Nyako NyakoZ NyakoRuntime NyakoRes NyakoBridge NyakoAPI
```

---

## 开发文档

| 文档 | 内容 |
|---|---|
| [快速开始](docs/01-quick-start.md) | 工具链、构建、部署、验收 |
| [插件基础](docs/02-plugin-basics.md) | SO 入口、元数据、scope、生命周期 |
| [Java Hook](docs/03-java-hook.md) | `NyakoModule`、前后回调、调原方法 |
| [规则与 Bridge](docs/04-legacy-rule-and-bridge.md) | `NyakoRule`、宽松匹配、`NyakoBridge` |
| [Native Hook](docs/05-native-hook.md) | PLT、inline、延迟、特征码、JNI |
| [资源注入](docs/06-resource-injection.md) | `APPEND` / `PREPEND`、aapt2、ID 对齐 |
| [资产与 dex 扫描](docs/07-assets-and-dexscan.md) | 内嵌资产、Direct Boot、混淆兜底 |
| [配置与打包](docs/08-config-and-packaging.md) | `.conf`、ZIP、命名规则 |
| [调试排障](docs/09-debugging.md) | logcat、常见错误、验收清单 |
| [API 速查](docs/10-api-reference.md) | C/Java API |
| [ROM 部署](docs/11-rom-deployment.md) | 核心、`app_process64`（需自备）、SELinux |

---

## 核心与部署

- 核心：`prebuilt/arm64-v8a/libnyako_core.so`
- Java 编译依赖：`prebuilt/nyako-api.jar`
- 管理器：`tools/NyakoManager.apk`
- 核心 SHA256：见 [prebuilt/README.md](prebuilt/README.md)
- 插件通过 `LOCAL_SHARED_LIBRARIES := nyako_core` 链接预编译核心

> `tools/NyakoManager.apk` 当前使用 **Android Debug** 证书签名，仅适合测试；正式分发前请使用你自己的 release key 重新签名。

ROM 侧需要：

```text
/system/lib64/libnyako_core.so
```

并让目标 ROM 的 `app_process64` 依赖它。**本仓库不提供 `app_process64`。**

---

## 环境与限制

- 本仓库只提供预编译核心，**不包含核心源码**，不能从此包重建核心。
- 不提供预编译 `app_process64`。
- SELinux 与 ROM、内核、厂商策略强相关：本方案仅为公开方案，暂不处理具体
  环境问题，请用户自行解决；实测配合静态 SELinux 规则可解决部分环境问题。
- 资源注入是异步排队，返回 0 只代表已接受，结果看 logcat `NyakoRes`。
- 插件必须显式声明 scope；`*` / 空 scope 不会匹配任何进程。
- 安装/启停/卸载不会在运行中的进程热替换 SO，需要重启作用域。
- 修改系统行为前请备份，并准备 recovery / fastboot 回退方案。

---

## 致谢

```text
Author: Nyako_desu
Thanks: pencil_QwQ, Maga_king, kylen, TUSB
```

**Public Edition! Strictly prohibited for paid firmware use!**

第三方组件及其许可证见 [licenses/](licenses/)。
