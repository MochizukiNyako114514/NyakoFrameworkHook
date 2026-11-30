# 07 内嵌资产与 dex 扫描

## 一、内嵌资产

### 1. 两种资产通道

| 通道 | 入口 | 目标位置 | 适合 |
|---|---|---|---|
| 旧资产 API | `nyako_materialize_assets` | `<filesDir>/nyako_assets/<name>`，回退 `/data/local/nyako/state/assets/` | 纯 native 插件 |
| 模块资源 API | `nyako_load_java_module` 的 `NyakoAsset[]` | `context.resource(name)` / `context.materialize(...)` | Java 模块 |

### 2. 构建期生成

把文件放进插件 `assets/`：

```text
plugins/libNyako_myfix/assets/demo_music.flac
```

构建脚本生成：

```text
demo_music_asset.h
  demo_music_asset_data
  demo_music_asset_len
```

多文件打包：

```text
plugins/libNyako_myfix/assets/zip/haptics/
├── a.bin
└── b.bin
```

构建期会压成 `haptics.zip`，再生成：

```text
haptics_asset.h
  haptics_asset_data
  haptics_asset_len
```

### 3. 旧资产 API

```c
typedef struct {
    const char* name;    // 相对文件名，不得含 '/' 或以 '.' 开头
    const unsigned char* data;
    unsigned int len;
} NyakoAsset;

int nyako_materialize_assets(const NyakoAsset* assets, int n);
```

示例：

```c
#include "nyako_simple_plugin.h"
#include "demo_music_asset.h"

static const NyakoAsset ASSETS[] = {
    { "demo_music.flac",
      demo_music_asset_data,
      demo_music_asset_len },
};

int nyako_plugin_main(const char* p) {
    if (!nyako_match_package(p, "com.example.target")) return 1;
    nyako_materialize_assets(ASSETS, 1); // 0 = 已排队
    return 0;
}
```

- 异步：等待 Application 就绪，最多 `240 × 0.5s`
- 返回 0 不是完成通知
- 已存在且大小一致的文件跳过
- 目标路径优先 `<filesDir>/nyako_assets/<name>`
- 失败回退 `/data/local/nyako/state/assets/`

### 4. 模块资源 API（推荐给 Java 模块）

SO 侧：

```cpp
static const NyakoAsset ASSETS[] = {
    { "music.flac", music_asset_data, music_asset_len },
};

nyako_load_java_module(dex, len, "hello",
    (const void*)nyako_plugin_main, "com.example.Entry",
    ASSETS, 1);
```

Java 侧：

```java
ByteBuffer bytes = context.resource("music.flac");

File music = context.materialize(appContext, "music.flac", true);
try (FileInputStream in = new FileInputStream(music)) {
    player.setDataSource(in.getFD());
}
```

路径：

```text
<filesDir>/nyako_modules/<id>/shared/<name>
<filesDir>/nyako_modules/<id>/private/<name>
```

- `shared=true`：文件标为 `nyako_data`，供其他进程读取
- `private`：仅宿主自己使用
- 新目录 0700；文件写完、校验、改标、0400、fsync，再原子替换
- 命中缓存也验证标签；失败明确抛 `IOException`
- system_server（`context.packageName == "android"`）使用
  `/data/system/nyako_modules/<id>/...`，仍由 system_server 自己创建目录

### 5. Direct Boot

ClassLoader/Application 就绪不等于 CE 存储已解锁。开机早期要用的资源应放到
Device Protected 存储：

```java
Context codeContext = hostContext.isDeviceProtectedStorage()
        ? hostContext : hostContext.createDeviceProtectedStorageContext();
if (codeContext == null || !codeContext.isDeviceProtectedStorage()) {
    throw new IOException("Device-protected Context unavailable");
}
File lib = context.materialize(codeContext, "libdexkit.so", true);
System.load(lib.getAbsolutePath());
```

失败要上报，不要先标记 JNI_READY。

## 二、dex 扫描

目标 APK 的 `classes*.dex` 可以在运行期扫描，用于：

- 按“类名+方法名”拿到真实完整签名
- OTA/混淆后按字符串指纹重新定位方法

纯 native 实现（zip + zlib + dex 结构解析），无外部依赖。

### 1. C 侧

```c
#include "nyako_dexscan.h"

NyakoDexQuery q;
memset(&q, 0, sizeof(q));
q.class_name     = "com/example/Foo";   // 或 "Lcom/example/Foo;"，NULL=不限
q.method_name    = "bar";               // NULL=不限
q.marker         = "some literal";      // 方法内字符串常量，NULL=不限
q.package_prefix = "com/example";       // NULL=不限
q.param_count    = -1;                  // -1=不限
q.return_type    = "Ljava/lang/String;";// NULL=不限

NyakoDexMatch m;
int n = nyako_dex_find_method(apk_path, &q, &m, 1);
if (n > 0) {
    // m.clazz   = "com/example/Foo"
    // m.method  = "bar"
    // m.sig     = "(...)Ljava/lang/String;"
}
```

> **大坑**：`memset` / `{}` 会把 `param_count` 初始化为 **0**，即“只匹配零参数”。
> 按名称/marker 查任意参数数时必须显式写 `-1`。

- 返回命中数（≤ `max_matches`）
- 出错返回 -1（文件不存在/不是 zip/无 dex）
- 扫描主 `classes.dex` 及 `classesN.dex`
- 进程内按文件身份 + mtime/ctime 缓存

### 2. Java 侧

把 `plugins/common/NyakoDexScan.java` 复制进插件 `dex/`，保持包名
`com.nyako.NyakoDexScan`。框架在装完规则后自动 RegisterNatives。

```java
import com.nyako.NyakoDexScan;

// 精确类名+方法名 → 拿真实签名
String[] r = NyakoDexScan.findMethod(
        apk,                 // target APK path
        "com.example.Foo",   // class
        "bar",               // method
        null,                // marker
        null,                // package prefix
        -1,                  // param count; -1 = any
        null,                // return type
        1);                  // max matches

// r == null 未命中
// r[0]="com/example/Foo" r[1]="bar" r[2]="(…)Ret"
```

OTA/混淆兜底：

```java
String[] m = NyakoDexScan.findMethod(
        apk, null, null,
        "provision_about_page_v85x",   // marker
        "com/android/settings",
        -1, null, 1);
```

`apk` 取法：

```java
((Context) thiz).getApplicationContext()
        .getApplicationInfo().sourceDir
```

或从任意 View/Activity 拿 Context。

### 3. 混淆 APP 的分层策略

混淆改变类名/方法名/字段名，但通常保留：

1. 字符串常量（URL、日志 tag、feature 名、SP key）
2. 方法结构（参数个数/返回类型）
3. AndroidManifest 组件与资源名

从稳到险：

| 层 | 手段 | 失效条件 |
|---|---|---|
| 1 | 精确类名+方法名 | 类/方法未混淆 |
| 2 | `REPLACE_METHOD_LOOSE` 按方法名对齐 | 方法名未混淆 |
| 3 | marker 指纹重定位，动态改写规则 | 字符串被加密/搬运 |
| 4 | marker + package_prefix + param_count + return_type | 组合过滤 |

注意：`NyakoRule` 只有一个 `method` 字段，目标与替换方法仍须同名；marker 找到
改名方法不等于已有对应替换 stub。

### 4. 边界

- marker 只在方法指令流里扫 `const-string`，不追踪跨方法/字段引用
- 商业壳的字符串运行时解密会让 marker 失效
- 扫描是 best-effort，不是反壳
- 扫描耗时通常几十毫秒，按需调用，不要在入口里对每个进程扫全部 APK

### 5. 典型工作流

1. 先精确查“类名+方法名”验证存在
2. 拿到真实签名，构建 NyakoRule
3. 失败时用 marker 在包前缀内重定位
4. 动态改写规则后再 `nyako_install_dex_data`
5. 在 package-ready 回调里做，不要在入口阻塞
