# Hello - 最小 Java Hook 示例

## 目录

```text
libNyako_example_hello/
├── Android.mk                 # ndk-build 模块定义
├── nyako_hello.cpp            # SO 入口：声明 scope，注册 Java 模块
├── dex/com/nyako/hello/Entry.java
├── hello.conf                 # 管理器配置 + ZIP 元信息
└── plugin_dex.h               # 构建时自动生成，不要手写
```

## 构建

在 SDK 根目录执行：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build_plugin.ps1 hello
```

产物：

```text
output/system/lib64/libNyako_hook_hello.so
```

把 SO 与 `hello.conf` 一起打成 ZIP，通过管理器安装：

```text
hello.zip
├── libNyako_hook_hello.so
└── hello.conf
```

## 改成你自己的目标

1. 把 `NYAKO_PLUGIN_DEFINE` 的 scope 改成真实包名。
2. 把 `hello.conf` 的 `scope` 同步改成同一个包名。
3. 把 `Entry.java` 里的 `com.example.target.MainActivity#getTitle`
   换成你自己的测试类/方法。
4. 重新构建、安装、重启目标 APP。

完整说明见 `docs/03-java-hook.md` 和 `docs/04-module-runtime-api.md`。
