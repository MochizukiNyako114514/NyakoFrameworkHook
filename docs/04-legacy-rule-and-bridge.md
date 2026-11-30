# 04 旧版规则（NyakoRule）与调原方法

`NyakoRule` 是事件驱动 Java Hook 的底层描述方式。它仍然完全可用，适合：

- 已经用旧版 Hook 框架写法迁移过来的插件
- 需要“替换方法体 + 手动调原方法”的场景
- 不想引入 `com.nyako.api` 模块入口的纯 native 插件

> 新模块推荐优先使用 [03-java-hook.md](03-java-hook.md) 的
> `NyakoModule + ModuleContext`；旧规则不需要为了升级框架重写。

## 1. 数据结构

```c
typedef enum {
    NYAKO_OP_REPLACE_METHOD       = 0,
    NYAKO_OP_REPLACE_CLASS        = 1,
    NYAKO_OP_REPLACE_METHOD_LOOSE = 2,
} NyakoOp;

typedef struct {
    int         op;
    const char* target_class;   // 目标类，点分：com.example.Foo
    const char* hook_class;     // DEX 里的替换类，点分：com.example.Hooks
    const char* method;         // 方法名（目标与替换方法同名）
    const char* hook_sig;       // 替换方法的完整 JNI 签名
} NyakoRule;
```

安装：

```c
int nyako_install(const char* dex_path, const NyakoRule* rules, int n);
int nyako_install_dex_data(const unsigned char* dex_data, unsigned int dex_len,
                           const NyakoRule* rules, int n);
```

- `nyako_install`：DEX 已存在于设备路径
- `nyako_install_dex_data`：DEX 内嵌在 SO（构建脚本生成 `plugin_dex.h`）
- 返回 0 表示**已接受/已排队**，不是所有规则都装上了
- 规则会复制；就绪前排队，ClassLoader 就绪后同步尝试

## 2. 精确替换（REPLACE_METHOD）

替换方法必须是：

- `public static`
- 方法名与目标相同
- 返回类型与目标严格一致
- 实例目标：参数前插一个 `Ljava/lang/Object;` 作为 `this`
- 静态目标：**不添加**虚构的 this

示例目标：

```java
package com.example.target;
public final class Foo {
    public String title(int count) { return "original:" + count; }
}
```

DEX 中的替换类：

```java
package com.example.hooks;
public final class Hooks {
    public static String title(Object thiz, int count) {
        return "hooked:" + count;
    }
}
```

规则：

```c
static const NyakoRule RULES[] = {
    {
        NYAKO_OP_REPLACE_METHOD,
        "com.example.target.Foo",
        "com.example.hooks.Hooks",
        "title",
        "(Ljava/lang/Object;I)Ljava/lang/String;"
    },
};
```

`hook_sig` 是**替换方法**的签名，所以实例目标带前置 Object。

## 3. REPLACE_CLASS

把替换类中所有 `public static` 方法逐个对到目标类的同名方法：

```c
{ NYAKO_OP_REPLACE_CLASS,
  "com.example.target.Foo",
  "com.example.hooks.FooHooks",
  "", "" },   // method/hook_sig 不使用
```

特点：

- 一条规则映射多个方法
- 签名由替换方法反射推导
- **不支持** `invokeOriginal`（不登记 slot）

## 4. 宽松匹配（REPLACE_METHOD_LOOSE）

用于移植旧版 `hookAllMethods` 语义：按方法名对齐目标类里所有同名声明方法，
不需要提前知道签名。

替换方法必须：

- `public static`
- 参数全声明为 `java.lang.Object`
- 返回 `Object` 或 `void`
- 按目标静态性声明两套形态：

| 目标 | 替换方法形态 | 参数数 |
|---|---|---|
| 实例方法，A 个参数 | `static Object m(Object thiz, Object p1..pA)` | A + 1 |
| 静态方法，A 个参数 | `static Object m(Object p1..pA)` | A |

静态目标没有接收者位，不能加虚构的 `thiz`。

示例：

```java
public static Object getData(Object thiz, Object type, Object mode) {
    Object forced = enumValueOf(mode, "DARK"); // 改参
    Object result = NyakoBridge.invokeOriginal(0, thiz,
            new Object[]{type, forced});
    return result;
}
```

约束：

- 目标方法参数必须是引用类型
- 返回引用或 void 都可以
- 含基本类型参数的重载会跳过并打日志
- 同名多形态必须参数数错开（Java 擦除规则）

## 5. 调用原方法：NyakoBridge

把 `plugins/common/NyakoBridge.java` **原样复制**进插件 `dex/`：

```text
dex/com/nyako/NyakoBridge.java
```

类名必须保持 `com.nyako.NyakoBridge`。框架在安装规则后按这个全名加载并绑定
native 实现；改名会导致 `UnsatisfiedLinkError`。

替换方法内：

```java
Object orig = NyakoBridge.invokeOriginal(
        0,              // slot = 当前 nyako_install_dex_data 规则数组下标
        thiz,           // 实例目标传接收者；静态目标传 null
        new Object[]{arg});
return orig;
```

### slot 契约

- `slot` = 该插件本次 `nyako_install_dex_data` 规则数组的**下标（0 起）**
- Hook 内调用时，框架按当前调用帧定位实际 Method；同名重载不会混用
- Hook 外调用要求该 slot/参数数量下只有一个已安装目标；有歧义抛异常
- 规则没装上 → `IllegalStateException`
- `REPLACE_CLASS` 不登记 slot

### 参数与返回值

- `args` 与目标参数一一对应
- 基本类型用包装类：`Integer`、`Long`、`Boolean`、`Float`、`Double`、`Short`、`Byte`、`Character`
- 返回值是 `Object`；void 返回 `null`
- 参数类型/数量不匹配由反射拒绝
- 原方法异常解开 `InvocationTargetException` 后原样传播

### 静态目标

| 目标 | `thiz` | `args` |
|---|---|---|
| 实例方法 | 接收者对象 | 目标参数（不含 this） |
| 静态方法 | `null` | 目标参数 |

## 6. 旧版 Hook 写法对照

| 旧版写法 | NyakoRule 写法 |
|---|---|
| before + `setResult(v)` | 直接 `return v;` |
| before + 条件放行 | `return NyakoBridge.invokeOriginal(slot, thiz, args);` |
| before 改 `args[i]` 后放行 | `invokeOriginal(slot, thiz, new Object[]{新参...})` |
| after 读结果再处理 | `Object r = invokeOriginal(...); ...; return r;` |
| after `setResult(v)` | `invokeOriginal(...); return v;` |

## 7. 构造性限制

- `<init>` 构造函数不支持（需要“构造后处理”时折叠到首个调用点）
- 抽象/接口方法解析成功也可能无效；hook 声明类，不 hook 接口
- 只查 `getDeclaredMethod`：目标方法必须声明在 `target_class` 指定的类里
- 替换方法体拿到的是实参副本，不能直接改调用方栈上的实参；用“改参 + 调原”
- 不自动处理 JIT 内联；必要时配合 `context.deoptimize(caller)` 或旧增强 API

## 8. 完整示例

- 最小 Java Hook：`plugins/libNyako_example_hello/`
- Native inline hook：`plugins/libNyako_example_native/`
- 资源注入：`plugins/libNyako_example_resource/`

旧版规则的核心写法可以直接套用上面的 `NyakoRule` + `NyakoBridge` 片段；
开发包为了控制源码体积，不再附带大型综合示例。
