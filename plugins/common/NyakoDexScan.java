package com.nyako;

/**
 * Java-side dex scanning provided by the Nyako framework (OTA fallback and
 * signature resolution). Copy this file verbatim into the plugin's dex/
 * directory (next to NyakoBridge.java). The framework auto-registers the
 * natives after installing rules, so replacement methods can call it directly.
 *
 * Usage (null/empty = any; paramCount -1 = any):
 * <pre>
 *   // 1) Exact class + method: get the real full signature.
 *   String[] r = NyakoDexScan.findMethod(apk, "com.example.Foo", "bar",
 *                                        null, null, -1, null, 1);
 *   // r == null: no match. Otherwise r[0]="com/example/Foo"
 *   // r[1]="bar" r[2]="(…)Ret".
 *
 *   // 2) OTA fallback: class/method names are obfuscated or changed;
 *   //    relocate them by a string marker.
 *   String[] r = NyakoDexScan.findMethod(apk, null, null,
 *                                        "provision_about_page_v85x",
 *                                        "com/android/settings", -1, null, 1);
 * </pre>
 *
 * How to get apk inside a replacement method:
 * <pre>
 *   Context ctx = (Context) thiz != null
 *           ? ((Context) thiz).getApplicationContext() : null;
 *   // or obtain it from any View/Activity:
 *   String apk = ctx.getApplicationInfo().sourceDir;
 * </pre>
 *
 * Results are identical to the native nyako_dex_find_method. Results are
 * cached per process and invalidated by dev/ino/size/mtime changes, so
 * repeated calls only parse the APK once.
 */
public final class NyakoDexScan {
    private NyakoDexScan() {
    }

    /**
     * Finds a method in all classes*.dex of an APK.
     *
     * @param apk        APK path (ApplicationInfo.sourceDir)
     * @param clazz      target class ("com/foo/Bar" or "Lcom/foo/Bar;"; null = any)
     * @param method     method name (null = any)
     * @param marker     string constant marker in the method body (null = any; for OTA fallback)
     * @param pkgPrefix  class name prefix ("com/android/settings"; null = any)
     * @param paramCount parameter count (-1 = any)
     * @param returnType full return type descriptor ("Ljava/lang/String;"; null = any)
     * @param max        legacy compatibility argument; this ABI returns only the first three-string match
     * @return null = no match or error; otherwise [0]=class name, [1]=method name, [2]=full signature
     */
    public static native String[] findMethod(String apk, String clazz, String method,
                                              String marker, String pkgPrefix,
                                              int paramCount, String returnType,
                                              int max);
}
