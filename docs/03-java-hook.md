# 03 Java 方法 Hook（推荐路径）

本路径使用：

- 内嵌 DEX 里的 `com.nyako.api.NyakoModule`
- `com.nyako.api.ModuleContext`
- `com.nyako.api.HookCallback` / `HookCall` / `HookHandle`

核心负责在目标 ClassLoader 就绪后加载 DEX、构造入口、调用
`onPackageReady`。你只需要在入口里注册 Hook。

## 1. SO 侧：提交内嵌 DEX

```cpp
#include "nyako_simple_plugin.h"
#include "plugin_dex.h"

NYAKO_PLUGIN_DEFINE("Hello", 1, "com.example.target", "最小 Java Hook")

int nyako_plugin_main(const char* process_name) {
    if (!nyako_match_package(process_name, "com.example.target")) return 1;

    return nyako_load_java_module(
        nyako_example_hello_plugin_dex_data,
        nyako_example_hello_plugin_dex_len,
        "hello",                                   // module_id，必须与 conf id 一致
        reinterpret_cast<const void*>(&nyako_plugin_main), // so_anchor
        "com.nyako.hello.Entry",                   // 入口类
        nullptr, 0);                               // 可选内嵌资产
}

NYAKO_PLUGIN_REGISTER()
```

`nyako_load_java_module` 参数：

| 参数 | 说明 |
|---|---|
| `dex` / `length` | 内嵌 DEX 数据，核心会复制 |
| `module_id` | 模块 ID；外置模块目录名也必须相同 |
| `so_anchor` | 指向本 SO 内任意函数，用于 `dladdr + realpath` 定位模块路径 |
| `entry_class` | 实现 `NyakoModule` 的类全名 |
| `assets` / `asset_count` | 可选，最多 64 项、合计 128 MiB |
| 返回值 | 0 = 已排队/接受，不等于入口或 Hook 已成功 |

### 需要把 Java native 方法绑定到本 SO

用 `nyako_load_java_module_ex`：

```cpp
static jstring JNICALL native_hello(JNIEnv* env, jclass, jstring name) {
    return env->NewStringUTF("hello from native");
}

static const NyakoModuleNativeMethod METHODS[] = {
    { "com/example/Entry", "nativeHello",
      "(Ljava/lang/String;)Ljava/lang/String;",
      reinterpret_cast<void*>(native_hello) },
};

nyako_load_java_module_ex(
    dex, len, "hello", (const void*)nyako_plugin_main,
    "com.example.Entry", nullptr, 0,
    METHODS, 1);
```

约束：

- 只绑定模块 DEX 内的类
- 入口构造之前完成绑定
- 不自动执行 `JNI_OnLoad`
- 不代管任意第三方库，也不放宽 linker namespace/SELinux

## 2. Java 侧：实现 NyakoModule

```java
package com.nyako.hello;

import com.nyako.api.*;
import java.lang.reflect.Method;

public final class Entry implements NyakoModule {
    @Override
    public void onPackageReady(ModuleContext context) throws Throwable {
        if (!"com.example.target".equals(context.packageName)) return;
        if (!ModuleConfig.bool(context.config.snapshot(), "enabled", true)) return;

        Class<?> target = Class.forName(
            "com.example.target.MainActivity", false, context.classLoader);
        Method method = target.getDeclaredMethod("getTitle");
        if (method.getReturnType() != String.class) return;

        context.hookOnce("hello-title", method, 0, new HookCallback() {
            @Override public void after(HookCall call) {
                if (!call.hasThrowable()) call.setResult("Hello Nyako");
            }
        });
    }
}
```

### ModuleContext 字段

| 字段 | 含义 |
|---|---|
| `moduleId` | `nyako_load_java_module` 的 module_id |
| `moduleDirectory` | `/data/local/nyako/modules/<id>`；内置模块为空 |
| `packageName` | 当前宿主包名；system_server 为 `android` |
| `processName` | 当前进程名（可能被归一为 `android`） |
| `sourceDir` | 宿主 APK 路径；system_server 可能为空 |
| `classLoader` | **宿主** ClassLoader，用它加载目标类 |
| `config` | `ModuleConfig`，读取 `<moduleDirectory>/<id>.conf` |

### 用哪个 ClassLoader

- 找宿主类：`context.classLoader`
- 模块自己的类/依赖：`Entry.class.getClassLoader()`

不要用 `Class.forName("宿主类")` 的单参版本；它可能落到模块自己的加载器。

## 3. hook 与 hookOnce

```java
HookHandle hookOnce(String id, Executable target, int priority, HookCallback cb);
HookHandle hook(String id, Executable target, int priority, HookCallback cb);
```

- `hookOnce`：相同 module + ID + 真实 Method 只安装一次；适合生命周期回调
  可能重复通知的场景。
- `hook`：相同 module + ID + 真实目标会**原子替换**旧回调；旧句柄不能移除
  继任者。
- `Executable` 可以是 `Method` 或 `Constructor`。
- `id` 长度 1..128。

`HookHandle.close()` 只移除本模块本次注册的回调；在途调用可能继续完成。

### 优先级

- 数值越大越先执行 `before`
- `after` 按逆序执行
- 同优先级按注册顺序

## 4. before / after 语义

```java
public abstract class HookCallback {
    public void before(HookCall call) throws Throwable {}
    public void after(HookCall call) throws Throwable {}
}
```

`HookCall`：

| 成员 | 说明 |
|---|---|
| `member` | 当前 Method/Constructor |
| `receiver` | 实例接收者；静态方法为 null |
| `arguments` | 参数数组，可直接改元素 |
| `getResult()` | 当前结果 |
| `getThrowable()` / `hasThrowable()` | 当前异常 |
| `isSkipped()` | 是否已短路原方法 |
| `setResult(v)` | 设置结果并短路，不再调用原方法 |
| `setThrowable(t)` | 设置异常并短路 |
| `resetOutcome()` | 清空结果/异常/短路状态 |

规则：

- `before` 中 `setResult` → 不执行原方法，直接进入 `after`
- `after` 中 `setResult` → 覆盖返回值
- 原方法抛出的异常原样传递；框架不会自动重跑原方法
- `before` 抛异常：清掉短路结果，保留参数修改，继续执行
- `after` 抛异常：恢复该回调之前的结果/异常
- 同一个 `HookCall` 不会跨线程或递归共享

### 读改参数 + 调原方法 + 改返回

```java
context.hookOnce("demo", method, 0, new HookCallback() {
    @Override public void before(HookCall call) {
        call.arguments[0] = "forced";
    }
    @Override public void after(HookCall call) throws Throwable {
        if (call.hasThrowable()) return;
        Object r = call.getResult();
        call.setResult("prefix-" + r);
    }
});
```

### 手动调用原方法

```java
Object result = context.invokeOriginal(method, receiver, arg1, arg2);
```

- `receiver`：实例方法传对象；静态方法传 `null`
- `args` 与目标参数一一对应
- 构造函数必须用原 `receiver`，不能 `newInstance` 再造一个对象
- 未安装 Hook 的构造函数原方法调用会被明确拒绝
- 原方法异常会原样抛出（`InvocationTargetException` 会被解开）

## 5. 构造函数 Hook

```java
Constructor<?> ctor = target.getDeclaredConstructor(Context.class);
context.hookOnce("host-view", ctor, 50, new HookCallback() {
    @Override public void after(HookCall call) {
        if (call.hasThrowable()) return;
        // 构造函数已经在 call.receiver 上执行完毕
        // 不要 new 一个新对象冒充原构造调用
    }
});
```

## 6. 静态字段写入

```java
Field field = target.getDeclaredField("SOME_DELAY");
context.setStaticField(field, 0);
```

- 先走普通 `Field.set`
- 仅在 static final 抛 `IllegalAccessException` 时，请求运行时清除该字段的
  final 标志后重试一次
- 无法撤销已经内联进调用方字节码的常量
- 不保证所有厂商 ART 布局都可写

## 7. 调用者反优化

```java
boolean ok = context.deoptimize(callerMethod);
```

- 把宿主的真实 Java 方法交给 Hook 引擎反优化
- 用于阻止已编译的调用者继续使用内联的旧目标
- 不安装替换、不调用原方法
- 返回 `false` 表示后端没有完成，不能当成功
- 拒绝抽象/native 方法以及框架自身方法

## 8. 配置读取

```java
Map<String, String> conf = context.config.snapshot();
boolean enabled = ModuleConfig.bool(conf, "enabled", true);
```

- 只读；不创建文件、不监听变化
- 缺失文件返回空快照
- 权限拒绝、目录、链接、非法编码、重复键、读中变化都会抛 `IOException`
- 布尔只接受 `true/false/1/0`；非法值抛异常，不静默回退
- 启动时读到的开关在下次作用域启动生效；需要动态开关的模块自己定义重读和
  撤销策略

## 9. 失败与重试

| 日志 | 含义 |
|---|---|
| `installed slot=N <Method>` | 该真实 Method 已安装 |
| `pending ... no compatible declared method` | 目标/替换形态不兼容 |
| `pending ... ClassNotFoundException` | 当前加载器找不到目标类 |
| `rules installed=N/M` | 本次加载器事件安装了几条规则 |
| `first callback slot=N` | 第一次实际进入回调 |

- 目标缺失不会阻止其余规则
- 缺失规则只在后续 ClassLoader 事件重试
- 晚注入不能补回已经执行过的方法
- 返回 0 不是“全部规则已生效”的证明

## 10. 完整示例

见：

```text
plugins/libNyako_example_hello/
```
