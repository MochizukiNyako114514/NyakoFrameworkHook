# 11 ROM 侧部署（给集成者）

插件开发只需要 `prebuilt/arm64-v8a/libnyako_core.so`；本页说明如何把它放进
ROM 并让目标进程加载。普通插件作者可以跳过。

## 1. 核心注入链路

```text
/system/bin/app_process64
  └─ DT_NEEDED: /system/lib64/libnyako_core.so
       └─ zygote fork 出 APP 进程
            └─ 进程名钩子（setArgv0 / PR_SET_NAME）
                 ├─ scope 门禁
                 ├─ 白名单门禁（可选）
                 └─ 扫描插件目录 → dlopen scope 命中的 libNyako_hook_*.so
                      └─ nyako_plugin_main(process_name)
```

核心由 ROM 侧已注入依赖的 `app_process64` 加载，**不是**通过 `LD_PRELOAD`
注入。这要求：

- `libnyako_core.so` 在 `/system/lib64`
- 目标 ROM 的 `app_process64` 的 `DT_NEEDED` 包含 `libnyako_core.so`
- 目标设备的 ABI 是 arm64-v8a

> 本开发包**不提供预编译的 `app_process64`**。集成者需要自行准备与目标
> Android 版本/ROM 匹配、且已加入 `libnyako_core.so` 依赖的
> `app_process64`。

## 2. 放置文件

```text
/system/lib64/libnyako_core.so
/system/lib64/libNyako_hook_<builtin>.so   （可选，内置插件）
/data/local/nyako/                          （外置模块/状态）
```

内置插件：

- 放在 `/system/lib64`
- 文件名 `libNyako_hook_*.so`
- 强制启用，不受管理器总开关控制

外置插件：

```text
/data/local/nyako/modules/<id>/
├── libNyako_hook_<name>.so
└── <id>.conf
```

状态/配置：

```text
/data/local/nyako/state/
├── scopes
├── manifest.json
├── whitelist          （可选）
└── res/               （可选，共享资源 APK）

/data/local/nyako/config/
├── safe_mode          （可选）
└── safe_mode_provider （可选）
```

## 3. app_process64（需自备）

本开发包**不提供 `app_process64`**，也不包含核心源码。ROM 集成者需要基于
目标 ROM 自带的 `app_process64`，为它加入 `libnyako_core.so` 的
`DT_NEEDED`。不同 Android 版本、不同 ROM 的 `app_process64` 不能混用。

检查依赖：

```bash
readelf -d /system/bin/app_process64 | grep NEEDED
```

应看到：

```text
libnyako_core.so
```

如果使用 `patchelf`：

```bash
patchelf --add-needed libnyako_core.so /system/bin/app_process64
```

> 修改 `app_process64` 是高危操作。不同 ROM 的 `app_process64` 与 ART/zygote
> 强绑定，错误替换会导致无法开机。务必保留原文件并准备 fastboot/recovery 回退。

## 4. SELinux

> **环境提示**：SELinux 与 ROM、内核、厂商策略强相关。以下规则仅供参考；
> 实际 AVC、标签和开机问题请自行排查解决，并准备回退方案。
>
> **公开方案说明**：本方案仅为公开方案，暂不处理具体环境问题，请用户自行
> 解决；实测配合静态 SELinux 规则可解决部分环境问题。

`/data/local/nyako/` 需要专用标签与访问规则：

```text
u:object_r:nyako_data:s0
```

仓库提供：

```text
selinux/nyako.cil
selinux/nyako.rule
selinux/file_contexts
selinux/nyako.rc
selinux/README.md
selinux/RUNTIME_PERMISSIONS.md
```

集成方式：

- 把 CIL 合入 ROM 的 `system/sepolicy`
- 把 `file_contexts` 条目合入
- 把 init rc 合入
- 或由兼容加载器应用 `nyako.rule`

不要把宿主域设为 permissive，也不要给普通 APP 开放整个 `/data`。

## 5. 目录权限

- `/data/local/nyako/` 及其子目录由 root 创建，标签 `nyako_data`
- 模块目录 `0755`
- 运行时状态文件由核心/管理器原子写入
- 插件运行不请求 su
- 普通 APP 只读取自己被允许的路径；共享资源需要显式标签规则

## 6. 管理器

`tools/NyakoManager.apk` 用于：

- 安装/卸载 ZIP
- 启停模块
- 编辑 conf
- 查看 scope/版本
- 重启作用域/设备

管理器写入模块目录仍使用 root。安装/启停/卸载只保存配置或更新索引，
**不会在运行中的进程热替换 SO**；必须重启目标作用域。

## 7. 安全模式

安全模式用于“插件导致无法开机/系统进程崩溃”时回退：

```text
/data/local/nyako/config/safe_mode_provider
/data/local/nyako/config/safe_mode
```

- `safe_mode_provider` 存在 → 安全模式激活
- `safe_mode` 存在 → 激活
- 激活后外置插件被禁用；内置插件按规则仍可能加载
- 具体行为见 `selinux/README.md`

## 8. 首次部署验证

```bash
# 1. 核心是否存在
adb shell ls -l /system/lib64/libnyako_core.so

# 2. app_process64 依赖
adb shell readelf -d /system/bin/app_process64 | grep nyako

# 3. 重启后看启动日志
adb logcat -s NyakoFrameworkHook Nyako NyakoZ

# 4. 目标进程是否出现
adb shell ps -A | grep com.example.target
```

预期：

```text
NyakoFrameworkHook: init start
NyakoFrameworkHook: Loaded 0 built-in plugin(s), 1 external plugin(s)!
...
```

## 9. 升级/回退

- 升级核心：替换 `/system/lib64/libnyako_core.so`，重启设备
- 升级插件：替换模块目录 SO/conf，重启目标作用域
- 回退：保留原核心、原 `app_process64`、原模块备份
- 系统作用域插件出问题可能需要 recovery/fastboot 回退

## 10. 边界

- 本开发包不保证在所有 ROM/Android 版本上可用
- 不提供核心源码，不能从此包重建核心
- 不承诺绕过安全检测/反 Hook
- 严格禁止用于付费固件
