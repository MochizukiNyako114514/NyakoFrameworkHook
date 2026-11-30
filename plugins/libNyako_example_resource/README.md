# Resource Demo - 资源注入示例

## 构建

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build_plugin.ps1 resource
```

构建脚本会把 `res/example.apk` 转成 `example_res.h`，然后编译插件 SO。
产物是 `output/system/lib64/libNyako_hook_resource.so`。

## 资源 APK 怎么来的

开发包只保留编译好的 `res/example.apk`，方便直接构建示例。需要改资源时，
自己建立 `myres-src/`（`AndroidManifest.xml` + `res/`），然后：

```powershell
$SDK = $env:ANDROID_SDK_ROOT  # 或 ANDROID_HOME
$AAPT2 = Join-Path $SDK 'build-tools\35.0.0\aapt2.exe'
$ANDROID_JAR = Join-Path $SDK 'platforms\android-35\android.jar'
Push-Location .\myres-src
& $AAPT2 compile --dir res -o compiled.zip
& $AAPT2 link -o ..\res\example.apk --manifest AndroidManifest.xml -I $ANDROID_JAR compiled.zip
Remove-Item compiled.zip
Pop-Location
```

## APPEND vs PREPEND

```c
nyako_inject_resource_data(example_res_data, example_res_len, NYAKO_RES_APPEND);
nyako_inject_resource_data(example_res_data, example_res_len, NYAKO_RES_PREPEND);
```

- `NYAKO_RES_APPEND`：新增资源；目标 APP 已有的同名资源不会被覆盖
- `NYAKO_RES_PREPEND`：同名资源优先；需要 API 28+，老系统自动回退 APPEND

PREPEND 如果要覆盖 APP 编译期引用的资源（`R.string.xxx`、布局里的 `@string/xxx`），
资源 APK 必须用目标 APP 的 `resources.arsc`/APK 做 `-I` 链接，确保 `(type_id, entry_id)`
槽位一致。只按名字访问（`getIdentifier`）时，APPEND 即可。

## 在目标 APP 里读取

```java
Resources res = context.getResources();
int id = res.getIdentifier("nyako_demo_string", "string", context.getPackageName());
// 注入后通常用目标包名或资源包名查找；具体以实际日志为准。
String text = id != 0 ? res.getString(id) : null;
```

完整原理和排障见 `docs/06-resource-injection.md`。
