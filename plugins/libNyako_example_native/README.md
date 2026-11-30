# Native Demo - inline hook 示例

构建：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build_plugin.ps1 native
```

产物：`output/system/lib64/libNyako_hook_native.so`。

示例 hook 了 libc 的 `open()`，只在路径包含 `nyako_demo_block` 时写日志：

```text
adb logcat -s NyakoNativeDemo
```

关键 API：

```c
int nyako_hook_inline(void* target_addr, void* hook_func, void** orig_func);
```

- `target_addr`：函数绝对地址，通常来自 `dlsym`
- `hook_func`：替换函数，签名必须与原函数一致
- `orig_func`：返回跳板地址，必须通过它调用原函数
- 任意函数可 hook，包括 `libart.so` 内部函数

PLT/GOT hook 见 `docs/05-native-hook.md` 的 `nyako_hook_plt`。
