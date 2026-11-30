package com.nyako.hello;

import com.nyako.api.HookCall;
import com.nyako.api.HookCallback;
import com.nyako.api.ModuleConfig;
import com.nyako.api.ModuleContext;
import com.nyako.api.NyakoModule;

import java.lang.reflect.Method;

/**
 * Minimal Java hook example.
 *
 * The target app needs a method like this (for demonstration only; replace it
 * with your own test target):
 *
 *   package com.example.target;
 *   public final class MainActivity {
 *       public String getTitle() { return "Original"; }
 *   }
 *
 * After the hook, it returns "Hello Nyako".
 */
public final class Entry implements NyakoModule {
    @Override
    public void onPackageReady(ModuleContext context) throws Throwable {
        // Double-check: the scope is already filtered by the SO, but still
        // verify the package/process precisely here.
        if (!"com.example.target".equals(context.packageName)) return;

        // Read the enabled switch from hello.conf; default to true when absent.
        if (!ModuleConfig.bool(context.config.snapshot(), "enabled", true)) return;

        // Use the host ClassLoader, not Entry.class.getClassLoader().
        Class<?> target = Class.forName("com.example.target.MainActivity",
                false, context.classLoader);
        Method method = target.getDeclaredMethod("getTitle");
        if (method.getReturnType() != String.class) return;

        // hookOnce: the same module + ID + real Method is installed only once.
        context.hookOnce("hello-title", method, 0, new HookCallback() {
            @Override
            public void after(HookCall call) {
                // The original method has already run; rewrite the result when
                // there is no exception.
                if (!call.hasThrowable()) call.setResult("Hello Nyako");
            }
        });
    }
}
