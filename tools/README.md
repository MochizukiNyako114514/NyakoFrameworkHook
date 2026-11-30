# 工具

## NyakoManager.apk

预编译管理器，用于安装/启停/卸载插件、编辑 conf、重启作用域。

- 需要 root 写入 `/data/local/nyako/`
- 插件运行本身不请求 su
- 安装/修改后需要重启目标作用域
- 当前 APK 使用 **Android Debug** 证书签名，仅适合测试；正式分发前请使用自己的 release key 重新签名

## app_process64

本开发包**不提供**预编译的 `app_process64`。ROM 集成者需要自行准备与目标
Android 版本/ROM 匹配、且已加入 `libnyako_core.so` 依赖的
`app_process64`。

详见 `docs/11-rom-deployment.md`。
