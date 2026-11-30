# 预编译产物

## libnyako_core.so

```text
路径:   prebuilt/arm64-v8a/libnyako_core.so
ABI:    arm64-v8a
SHA256: 9276D7821E64334E7856BAA47BE2773DF71F5D1C7A17F0A8A337B74A5C587813
```

这是本开发包唯一的核心产物，**不提供核心源码**。

启动日志（logcat tag `NyakoFrameworkHook`）：

```text
NyakoFrameworkHook: init start
NyakoFrameworkHook: Loaded x built-in plugin(s), x external plugin(s)!
NyakoFrameworkHook: Author: Nyako_desu
NyakoFrameworkHook: thanks: pencil_QwQ,Maga_king,kylen,TUSB
NyakoFrameworkHook: Public Edition!
NyakoFrameworkHook: Strictly prohibited for paid firmware use!
NyakoFrameworkHook: Hello!
```

## nyako-api.jar

```text
路径: prebuilt/nyako-api.jar
用途: Java 模块的 compileOnly 依赖
内容: com.nyako.api.{NyakoModule, ModuleContext, ModuleConfig,
                      HookCallback, HookCall, HookHandle}
```

不要把 `nyako-api.jar` 里的类打包进插件 DEX；构建脚本只会把它放在
`javac`/`d8` 的 classpath 中。

## 使用方式

- 插件链接：`LOCAL_SHARED_LIBRARIES := nyako_core`
- Java 编译：构建脚本自动使用 `prebuilt/nyako-api.jar`
- 部署：核心放到 `/system/lib64/libnyako_core.so`，由 ROM 侧已注入
  `DT_NEEDED` 的 `app_process64` 加载；本开发包不提供 `app_process64`

详细说明见 `docs/11-rom-deployment.md`。
