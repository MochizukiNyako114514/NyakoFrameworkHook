// -----------------------------------------------------------------------------
// Nyako SDK - resource injection example
//
// Demonstrates two resource injection modes:
//   APPEND  - add resources without replacing existing ones.
//   PREPEND - same-name resources take priority (override; API 28+).
//
// The example resource APK is res/example.apk; the build script generates
// example_res.h:
//   example_res_data / example_res_len
//
// The resource APK contains:
//   string   nyako_demo_string = "Hello from Nyako resource"
//   color    nyako_demo_color
//   drawable nyako_demo_shape
//
// Note: APPEND works with any package name. For PREPEND, if you need to
// override resource IDs referenced at app compile time (R.xxx or @id in
// layouts), build the resource APK against the target app (-I target.apk) so
// the IDs match. Name-based access (getIdentifier) does not have this
// restriction.
// -----------------------------------------------------------------------------
#include "nyako_simple_plugin.h"
#include "example_res.h"

#define TAG "NyakoResourceDemo"

int nyako_plugin_main(const char* process_name) {
    if (!nyako_match_package(process_name, "com.example.target")) return 1;

    // Option A: inject the resource APK embedded in the SO (recommended;
    // ships with the plugin). A return value of 0 only means queued; check
    // logcat tag "NyakoRes" for the result.
    int rc = nyako_inject_resource_data(example_res_data, example_res_len,
                                        NYAKO_RES_APPEND);

    // Option B: inject a resource APK that already exists on the device.
    // Useful for large resource packs or when the manager updates resources
    // separately.
    // int rc2 = nyako_inject_resource_apk(
    //     "/data/local/nyako/state/res/example.apk", NYAKO_RES_APPEND);

    PLUGIN_LOG(TAG, "resource inject queued: %d", rc);
    return 0;
}

NYAKO_PLUGIN_REGISTER()
NYAKO_PLUGIN_DEFINE("Resource Demo", 1, "com.example.target",
                    "Resource injection/override example: string, color, drawable")
