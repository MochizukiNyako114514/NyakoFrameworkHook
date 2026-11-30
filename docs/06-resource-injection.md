# 06 资源注入与替换

资源注入把额外资源 APK 挂进目标 APP 的 `AssetManager`，让目标 APP 能通过
`getIdentifier`、`inflate`、`R.xxx` 等方式访问新增/替换的 string、drawable、
layout、color 等资源。

## 1. API

```c
#define NYAKO_RES_APPEND   0
#define NYAKO_RES_PREPEND  1

int nyako_inject_resource_apk(const char* apk_path, int flags);

int nyako_inject_resource_data(const unsigned char* apk_data,
                               unsigned int apk_len, int flags);
```

| API | 输入 |
|---|---|
| `nyako_inject_resource_apk` | 设备上已存在的资源 APK 路径 |
| `nyako_inject_resource_data` | SO 内嵌的资源 APK 字节（如 `example_res_data/_len`） |

数据会被复制，调用后可以立即释放原始缓冲区。

### 返回值

返回 `0` **只表示已排队/已接受**。资源注入是异步的：核心等待 Application
就绪，最多 `240 × 0.5s`。结果看 logcat：

```bash
adb logcat -s NyakoRes
```

## 2. APPEND 与 PREPEND

| flags | 行为 | 适用 |
|---|---|---|
| `NYAKO_RES_APPEND` | 追加：新增资源；不覆盖目标已有同名资源 | 新增字符串、图标、布局、颜色 |
| `NYAKO_RES_PREPEND` | 前置：同名资源优先于目标自身 | 覆盖已有资源 |

`PREPEND` 需要 **API 28+**（`setApkAssets`）。老系统会自动回退为 APPEND 并
打 warning。

## 3. 最关键：资源 ID 对齐

Android 资源解析按 `(type_id, entry_id)` 槽位进行，**不按名字查**。这决定了
两种使用方式：

### 3.1 按名字访问（APPEND 就够了）

```java
Resources res = context.getResources();
int id = res.getIdentifier("nyako_demo_string", "string", context.getPackageName());
if (id != 0) {
    String text = res.getString(id);
}
```

只要资源名相同即可，不要求 ID 对齐。

### 3.2 覆盖“APP 编译期引用”（PREPEND 必须对齐）

如果目标 APP 的布局里写的是：

```xml
<TextView android:text="@string/app_name" />
```

或代码里写的是：

```java
R.string.app_name
```

那么它使用的是**编译期生成的资源 ID**。此时：

- 资源 APK 必须用目标 APP 的资源表/APK 作为 `-I` 链接
- 让 `(type_id, entry_id)` 与目标一致
- 仅“同名”不够

示例：

```powershell
& aapt2 link -o myres.apk `
  --manifest AndroidManifest.xml `
  -I target-app.apk `
  -I android.jar `
  compiled.zip
```

> `target-app.apk` 是目标 APP 的安装包（或至少包含它的 `resources.arsc`）。
> 不同 ROM/版本的目标 APP 资源 ID 可能变化，OTA 后要重新链接。

## 4. 构建资源 APK

### 4.1 资源源码

开发包只保留编译好的 `plugins/libNyako_example_resource/res/example.apk`。
需要修改示例资源时，自行建立下面的源码目录：

```text
myres-src/
├── AndroidManifest.xml
└── res/
    ├── values/strings.xml
    ├── values/colors.xml
    └── drawable/nyako_demo_shape.xml
```

`AndroidManifest.xml`：

```xml
<?xml version="1.0" encoding="utf-8"?>
<manifest xmlns:android="http://schemas.android.com/apk/res/android"
    package="com.nyako.example.res">
    <application android:hasCode="false" />
</manifest>
```

### 4.2 aapt2 编译

```powershell
$SDK = $env:ANDROID_SDK_ROOT  # 或 ANDROID_HOME
$AAPT2 = Join-Path $SDK 'build-tools\35.0.0\aapt2.exe'
$ANDROID_JAR = Join-Path $SDK 'platforms\android-35\android.jar'

Push-Location .\myres-src
& $AAPT2 compile --dir res -o compiled.zip
& $AAPT2 link -o ..\res\myres.apk `
    --manifest AndroidManifest.xml `
    -I $ANDROID_JAR `
    compiled.zip
Remove-Item compiled.zip
Pop-Location
```

### 4.3 放进插件

构建脚本会扫描：

- 插件根目录 `*.apk`
- `res/*.apk`

生成：

```text
example.apk → example_res.h
           → example_res_data / example_res_len
```

代码：

```cpp
#include "nyako_simple_plugin.h"
#include "example_res.h"

int nyako_plugin_main(const char* process_name) {
    if (!nyako_match_package(process_name, "com.example.target")) return 1;
    return nyako_inject_resource_data(example_res_data, example_res_len,
                                      NYAKO_RES_APPEND);
}
NYAKO_PLUGIN_REGISTER()
```

完整示例：`plugins/libNyako_example_resource/`。

## 5. 资源 APK 的存放与发布

### 5.1 内嵌数据

`nyako_inject_resource_data` 的字节会被核心复制，然后核心写到目标 APP 可读的
位置：

- 优先 `<filesDir>/nyako_res/`
- 失败回退 `/data/local/nyako/state/res/`

第三方 APP 对共享目录可能没有写权限，所以优先私有 `filesDir`。

### 5.2 外部 APK

`nyako_inject_resource_apk` 适合：

- 资源包较大
- 需要由管理器单独更新资源
- 多个插件共享同一份资源

路径必须目标进程可读。常用：

```text
/data/local/nyako/state/res/example.apk
```

注意 SELinux 标签；共享目录需要 `nyako_data` 规则。

### 5.3 幂等

同一路径在进程内只注入一次。进程重启后会重新注入。

## 6. 边界与限制

- 注入之后因配置变更新建的 `ResourcesImpl` 不包含注入路径
- `PREPEND` 不能保证覆盖所有资源缓存；某些 ROM 会缓存 `Resources`
- 资源 ID 槽位冲突时，后注入的可能覆盖先注入的；不要多个插件覆盖同一资源
- 注入不改变目标 APP 的 `packageName`；`getIdentifier` 的 `defPackage` 需要
  用目标包名或资源包名试一次
- 如果目标 APP 使用 `AssetManager.openFd` 读取 APK 内未压缩资源，注入的资源
  APK 不保证满足该模式；改用普通文件/`MediaPlayer.setDataSource(path)`
- 资源注入只解决资源解析，不解决权限、签名、SELinux 或业务逻辑

## 7. 与内嵌资产的区别

| 能力 | 用途 | 路径 |
|---|---|---|
| 资源注入 | 让 Android 资源系统识别 string/drawable/layout | AssetManager |
| 内嵌资产 | 把任意二进制（音频、so、模型）落到 APP 可读文件 | `filesDir/nyako_assets/` |
| 模块资源 | `NyakoModule` 的 `context.resource/materialize` | `filesDir/nyako_modules/<id>/` |

需要“APP 里能 `R.xxx` / `getIdentifier`” → 资源注入。

需要“播放一段音乐/加载一个 so” → 内嵌资产或模块资源。

## 8. 排障

```bash
adb logcat -s NyakoRes
```

| 日志/现象 | 检查 |
|---|---|
| 返回 0 但没效果 | 只是排队；等 Application 就绪；看 `NyakoRes` |
| `setApkAssets` 不可用 | 系统 < API 28；PREPEND 回退 APPEND |
| 按名字找不到 | 包名/资源名写错；`getIdentifier` 的 defPackage |
| 覆盖布局无效 | 资源 ID 没对齐；用目标 APK `-I` 重新链接 |
| 注入后闪退 | 资源 APK 损坏/包名冲突/资源 ID 冲突；先只注入一个 string 测试 |
