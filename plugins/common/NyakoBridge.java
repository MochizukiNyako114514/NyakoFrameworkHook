package com.nyako;

/**
 * Nyako "call original method" bridge. Copy this file verbatim into the
 * plugin's dex/ directory (the build script compiles it into the plugin dex).
 * Replacement methods can then call the original method:
 *
 * <pre>
 *   // Rule array index 2 hooks foo.bar(int)Ljava/lang/String;
 *   public static String bar(Object thiz, int arg) {
 *       // before logic...
 *       Object orig = NyakoBridge.invokeOriginal(2, thiz, new Object[]{arg});
 *       // after logic: rewrite arguments, override the result, or pass through
 *       return orig == null ? null : (String) orig;
 *   }
 * </pre>
 *
 * Slot contract: slot is the index (zero-based) in the rule array passed to
 * this plugin's nyako_install_dex_data call. REPLACE_METHOD and
 * REPLACE_METHOD_LOOSE can call the original; REPLACE_CLASS does not register
 * a slot. If the rule was not installed, invokeOriginal throws
 * IllegalStateException.
 *
 * Argument shape: thiz is the receiver for instance methods (NULL for static
 * targets); args contains all arguments, with primitive values boxed
 * (Integer/Long/Boolean/...). Reflection rejects argument/type mismatches.
 * The return value is Object (boxed primitives; null for void).
 *
 * Changing arguments: pass the modified array to invokeOriginal. The original
 * method receives your array, not the caller's original values.
 *
 * Exceptions: exceptions from the original propagate unchanged; they are not
 * converted to a successful null, and the original is not re-run automatically.
 * Inside a hook, the current call frame disambiguates same-arity overloads.
 * Outside a hook, only a unique installed target is allowed.
 */
public final class NyakoBridge {
    private NyakoBridge() {
    }

    public static native Object invokeOriginal(int slot, Object thiz, Object[] args);

    // ---- Native before/after dispatchers used by the enhanced API ----
    // (framework-internal; do not call directly.)
    // When nyako_install_method_hook_ex installs a hook, the framework copies
    // the corresponding dispatcher method as a trampoline: invoking the target
    // enters that dispatcher's native implementation, which calls the plugin's
    // C callbacks (before/after). hookDispatchN has N Object parameters.
    // Selection rule: non-static target total = target argument count + 1 (the
    // first is the receiver); static target total = target argument count (the
    // first parameter is ignored by the framework).
    public static native Object hookDispatch0();
    public static native Object hookDispatch1(Object p1);
    public static native Object hookDispatch2(Object p1, Object p2);
    public static native Object hookDispatch3(Object p1, Object p2, Object p3);
    public static native Object hookDispatch4(Object p1, Object p2, Object p3,
                                              Object p4);
}
