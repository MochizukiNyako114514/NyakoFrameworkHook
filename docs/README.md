# NyakoFrameworkHook 开发文档

本目录面向插件开发者。建议按顺序阅读：

1. [快速开始](01-quick-start.md) — 环境、构建、安装、验收
2. [插件基础](02-plugin-basics.md) — SO 入口、元数据、scope、生命周期
3. [Java Hook（推荐）](03-java-hook.md) — `NyakoModule` + `ModuleContext` + 前后回调
4. [旧版规则与调原方法](04-legacy-rule-and-bridge.md) — `NyakoRule` + `NyakoBridge`
5. [Native Hook](05-native-hook.md) — PLT、inline、延迟、特征扫描、JNI
6. [资源注入与替换](06-resource-injection.md) — APPEND / PREPEND、aapt2、ID 对齐
7. [内嵌资产与 dex 扫描](07-assets-and-dexscan.md) — 音频/图片/so、marker 兜底
8. [配置与打包](08-config-and-packaging.md) — `.conf`、ZIP、命名规则
9. [调试与排障](09-debugging.md) — logcat、常见错误、验收清单
10. [API 速查](10-api-reference.md) — C/Java 接口签名
11. [ROM 部署](11-rom-deployment.md) — 核心、app_process64（需自备）、SELinux、管理器

## 先记住这 6 条

1. 插件是一个 `libNyako_hook_*.so`，导出 `nyako_plugin_entry`。
2. 必须用 `NYAKO_PLUGIN_DEFINE` 声明真实 scope；`*`/空串不匹配任何进程。
3. `nyako_plugin_main` 在进程极早期同步调用：不要等待 Application，不要阻塞。
4. Java Hook 用 `nyako_load_java_module` 提交内嵌 DEX；入口在就绪事件里执行。
5. 资源注入是异步队列：返回 0 只是“已接受”，结果看 `NyakoRes`。
6. 构建产物名必须是 `libNyako_hook_<名字>.so`，ZIP 内恰好一个 SO + 一个 conf。

## 运行日志

核心启动时输出：

```text
NyakoFrameworkHook: init start
NyakoFrameworkHook: Loaded 0 built-in plugin(s), 1 external plugin(s)!
NyakoFrameworkHook: Author: Nyako_desu
NyakoFrameworkHook: thanks: pencil_QwQ,Maga_king,kylen,TUSB
NyakoFrameworkHook: Public Edition!
NyakoFrameworkHook: Strictly prohibited for paid firmware use!
NyakoFrameworkHook: Hello!
```
