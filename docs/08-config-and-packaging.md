# 08 配置与打包

## 1. 外置模块目录

管理器安装 ZIP 后：

```text
/data/local/nyako/modules/<id>/
├── libNyako_hook_<name>.so
└── <id>.conf
```

- `id` 只作目录名，不在管理器里显示
- 管理器显示名/版本/作者来自 conf 的 `name` / `version` / `author`
- 内置插件在 `/system/lib64`，不读取外置 conf

## 2. conf 格式

UTF-8 纯文本，`key=value`。**业务条目在前，元信息在底部**：

```properties
# 启用标题替换 | Enable title replacement
enabled=true

# 卡片样式 | Card style
card_style=2

version=1.0
name=Hello
id=hello
author=Nyako
description=最小 Java Hook 示例
scope=com.example.target
```

### 业务条目

- 布尔：`true/false/1/0` → 管理器显示为开关
- 其他值 → 文本输入
- 每条上方的 `# 中文 | English` 注释作为本地化标题
- 插件代码必须主动读取这些值；只写配置不会自动生效

### 元信息

保留键：

```text
version
name
id
author
description
scope
```

- `name`、`version` 必填
- `description`、`author`、`scope` 可空
- `scope` 只在 SO getter 缺失/返回占位 `*` 时作为回退
- 值按首个 `=` 分割；行内 ` # ` 视为注释
- 支持 BOM、LF/CRLF、空行、整行 `#` 注释
- 重复键会被拒绝

### 子页面

```properties
# 设置美化 | Settings
settings_enabled=true

# @page settings=设置美化 | Settings
# 双色卡片 | Dual tone
settings.custom_dual=true
# 关于设备音乐 | About-device music
settings.music_enabled=true
```

- `# @page <prefix>=中文 | English` 把相同 `<prefix>.` 的条目放进子页面
- 根开关 `settings_enabled` 不跟随移动
- 保存时仍使用完整原始键名
- 输入值不允许换行或 NUL

## 3. 读取配置

### Java

```java
Map<String, String> conf = context.config.snapshot();
boolean enabled = ModuleConfig.bool(conf, "enabled", true);
String style = conf.get("card_style");
```

- 只读；不监听变化
- 缺失文件返回空快照
- 权限拒绝/目录/链接/非法编码/重复键/读中变化 → `IOException`
- 布尔非法值 → `IOException`，不静默回退
- 启动时读取的开关在下次作用域启动生效

### Native

Native 插件可以自己读：

```cpp
#include "nyako_storage_paths.h"

// /data/local/nyako/modules/<id>/<id>.conf
```

或者由 Java 模块读取后通过 native 方法/全局状态共享。注意不要用 su，不要把
配置写到共享目录。

## 4. ZIP 安装规则

一个 ZIP 必须：

- 恰好一个 ARM64 `libNyako_hook_*.so`
- 恰好一个可解析的 conf（推荐 `<id>.conf`）

可以放在 ZIP 根目录，或同一个一级文件夹：

```text
hello.zip
├── libNyako_hook_hello.so
└── hello.conf
```

```text
hello.zip
└── hello/
    ├── libNyako_hook_hello.so
    └── hello.conf
```

不允许：

- 多个 SO / 多个 conf
- 安装脚本
- `module.prop`
- 核心、`app_process64`、APK、散装资源

安装是原子的：先完整校验，再写入；同名升级允许，中途失败回滚旧 SO/conf。

## 5. 命名一致性

以下三个名字必须一致：

```text
1. conf 的 id=hello
2. nyako_load_java_module(..., "hello", ...) 的 module_id
3. 安装目录 /data/local/nyako/modules/hello/
```

否则：

- 模块资源路径不对
- conf 读取不到
- 管理器显示/安装校验失败

SO 文件名本身可以是 `libNyako_hook_任意名.so`，但目录名必须是 `<id>`。

## 6. 构建产物

`build_plugin.ps1` 输出：

```text
output/system/lib64/libNyako_hook_<name>.so
```

插件目录里的临时文件：

```text
plugin_dex.h          ← dex/ 编译结果
<business>_dex.h      ← src/ 编译结果
<stem>_res.h          ← res/*.apk 或根目录 *.apk
<stem>_asset.h        ← assets/*
```

这些头文件由脚本生成，**不要手写**。构建结束会清理
`obj/`、`libs/`、`dex_out/`、`src_out/`、`tmp_classes/`。

## 7. 安装、升级、卸载

- 安装/升级/启停/卸载只更新持久配置或索引
- **不在运行中的进程里热替换 SO**
- 必须重启目标作用域；系统作用域需要完整重启设备
- 已加载的 native hook/Java hook 可能持续到进程退出
- 管理器不会自动重启手机

## 8. 开关层级

| 开关 | 存储 | 作用 |
|---|---|---|
| 模块总开关 | 管理器启用清单 | 是否加载该模块 |
| 功能开关 | `<id>.conf` | 插件自己的业务行为 |
| 安全模式 | `/data/local/nyako/config/safe_mode*` | 禁用外置模块 |
| 白名单 | `/data/local/nyako/state/whitelist` | 注入级进程过滤 |

总开关关闭后，插件不会被加载；功能开关关闭后，插件仍加载，但代码应跳过 Hook。

## 9. 管理器

`tools/NyakoManager.apk` 是预编译管理器，用于：

- 安装/卸载 ZIP
- 查看模块名、版本、scope
- 编辑业务配置
- 启停模块
- 重启作用域 / 设备

管理器需要 root 写入 `/data/local/nyako/`；插件运行本身不请求 su。

## 10. 版本与兼容

- 旧 `.conf` 六字段格式仍可读取，但新安装只接受新格式
- 使用新 API（如 `context.deoptimize`）的插件必须配套新核心
- 本 SDK 的 `prebuilt/arm64-v8a/libnyako_core.so` 已包含本文档描述的接口
- 不要只更新 `nyako-api.jar` 而不更新核心；编译通过不等于运行时支持
