# 09 调试与排障

## 1. 先看哪些日志

```bash
adb logcat -c
adb logcat -s NyakoFrameworkHook Nyako NyakoZ NyakoRuntime NyakoRes NyakoBridge NyakoAPI NyakoWL
```

| tag | 内容 |
|---|---|
| `NyakoFrameworkHook` | 启动横幅、插件数量、作者信息 |
| `Nyako` | 核心：扫描、插件加载、作用域 |
| `NyakoZ` | zygote 钩子：进程名、加载数量 |
| `NyakoRuntime` | Java 模块：入口、规则安装、回调 |
| `NyakoRes` | 资源/资产排队与落盘 |
| `NyakoBridge` | `NyakoBridge` 绑定 |
| `NyakoAPI` | Java 侧 dex 扫描绑定 |
| `NyakoWL` | 白名单 |
| 插件自定义 tag | `PLUGIN_LOG("MyTag", ...)` |

## 2. 启动横幅

目标进程第一次初始化框架时：

```text
NyakoFrameworkHook: init start
NyakoFrameworkHook: Loaded 0 built-in plugin(s), 1 external plugin(s)!
NyakoFrameworkHook: Author: Nyako_desu
NyakoFrameworkHook: thanks: pencil_QwQ,Maga_king,kylen,TUSB
NyakoFrameworkHook: Public Edition!
NyakoFrameworkHook: Strictly prohibited for paid firmware use!
NyakoFrameworkHook: Hello!
```

- 没有这组日志：进程没被 scope 门禁命中，或白名单/安全模式阻止，或核心没被加载
- 数量为 0/0：插件没被扫描到（路径、文件名、目录名不对）

随后：

```text
Nyako:   plugin 'Hello' LOADED for scope 'com.example.target'
NyakoZ: Loaded 1 plugins for process 'com.example.target'
```

## 3. 进程/作用域问题

### 3.1 确认目标进程名

```bash
adb shell ps -A | grep com.example.target
adb shell cat /proc/<pid>/cmdline
```

### 3.2 检查声明缓存

```bash
adb shell cat /data/local/nyako/state/scopes
adb shell cat /data/local/nyako/state/manifest.json
```

- `scopes` 不存在：首次激活会重新扫描
- 进程不在 scopes：检查 SO 的 `NYAKO_PLUGIN_DEFINE` 与 conf 的 scope
- 修改 scope 后需要重启作用域（或重新触发扫描）

### 3.3 白名单

```bash
adb shell cat /data/local/nyako/state/whitelist
```

文件存在时，只有列出的进程会激活框架。临时测试可重命名/删除该文件（注意
这会改变安全行为）。

### 3.4 安全模式

```bash
adb shell ls -l /data/local/nyako/config/
```

`safe_mode` / `safe_mode_provider` 存在时外置插件被禁用；内置插件仍按规则。

## 4. 插件没加载

| 检查项 | 说明 |
|---|---|
| 文件名 | 必须是 `libNyako_hook_*.so` |
| 目录 | 外置在 `/data/local/nyako/modules/<id>/` |
| 架构 | 必须 arm64-v8a |
| 依赖 | 插件链接 `libnyako_core.so`；核心必须在 `/system/lib64` |
| scope | `*`/空串不匹配任何进程 |
| 开关 | 模块总开关是否启用 |
| 重启 | 安装/修改后是否重启了目标进程 |

可以用 `readelf -d` 查看插件依赖：

```bash
readelf -d libNyako_hook_hello.so | grep NEEDED
```

应看到 `libnyako_core.so`。

## 5. Java Hook 没生效

| 日志 | 含义 | 处理 |
|---|---|---|
| `ClassNotFoundException` | 当前加载器找不到目标类 | 类名/包名/ClassLoader 错误 |
| `NoSuchMethodException` | 方法名/参数签名不匹配 | 用 dex 扫描或 jadx 确认签名 |
| `pending ... no compatible declared method` | 替换形态与目标不兼容 | 检查 static、参数数、基本类型 |
| `rules installed=N/M` | 只装上了 N 条 | 看剩余 pending |
| `installed slot=N` | 规则已安装 | 确认是否早于目标首次调用 |
| 没有 `first callback` | 方法没被调用或未命中 | 触发目标页面/功能 |

常见原因：

- 用了 `Entry.class.getClassLoader()` 找宿主类
- 目标方法声明在父类/接口，但规则写了子类/接口
- 目标是抽象方法，实际调用落在实现类
- 方法已被 JIT 内联；尝试 `context.deoptimize(caller)`
- 目标方法在 Hook 安装前已经执行过

## 6. NyakoBridge / invokeOriginal

| 现象 | 原因 |
|---|---|
| `UnsatisfiedLinkError` | DEX 里没有 `com.nyako.NyakoBridge`，或改名 |
| `IllegalStateException` | slot 没登记 / 规则没装上 / REPLACE_CLASS |
| 参数异常 | args 数量/类型不匹配；基本类型不能传 null |
| 原方法异常 | 原样传播；不要 catch 后重跑原方法 |

自检日志：

```text
NyakoBridge: bridge bound
NyakoRuntime: installed slot=0 ...
```

## 7. 资源注入

```bash
adb logcat -s NyakoRes
```

| 现象 | 处理 |
|---|---|
| 返回 0 但没变化 | 异步；等 Application 就绪；看日志 |
| PREPEND 无效 | API < 28 自动回退；或资源 ID 未对齐 |
| 按名字取不到 | `getIdentifier` 的包名/资源名；先只注入一个 string |
| 闪退 | 资源 APK 损坏、ID 冲突、包名冲突 |

检查资源 APK：

```bash
aapt2 dump resources example.apk
```

## 8. Native 崩溃

- 抓 `tombstone` / `adb logcat -b crash`
- 确认 hook 函数签名与原函数完全一致（尤其 varargs）
- 确认 `orig_func` 非空再调用
- 不要 hook 正在使用的日志/内存分配路径，避免递归
- inline hook 失败时不要继续调用空跳板
- 卸载 hook 前确认没有并发调用；优先重启作用域

## 9. SELinux

```bash
adb shell dmesg | grep avc
adb shell ls -Z /data/local/nyako /data/local/nyako/modules
```

- `/data/local/nyako/` 树应为 `u:object_r:nyako_data:s0`
- 普通 APP 读取共享资源需要对应规则
- 不要把宿主设为 permissive 来“解决”问题
- 参考 `selinux/README.md` 与 `selinux/RUNTIME_PERMISSIONS.md`

## 10. 验收清单

- [ ] 目标进程出现启动横幅
- [ ] `plugin '...' LOADED`
- [ ] Java 入口日志（自己加的）
- [ ] `installed slot=...` 或 native hook 安装日志
- [ ] 实际功能生效（不是只有安装日志）
- [ ] 关闭总开关 + 重启后恢复原行为
- [ ] 强停重开 3~5 次仍稳定
- [ ] 系统作用域测试前已备份、已知如何救砖

## 11. 救砖/回退

- 安全模式会禁用外置插件
- 内置插件需要改 ROM 或恢复 `/system/lib64`
- 系统作用域插件出问题可能需要恢复备份/重刷
- 测试签名验证、包管理、SystemUI 等高风险功能前先备份数据
