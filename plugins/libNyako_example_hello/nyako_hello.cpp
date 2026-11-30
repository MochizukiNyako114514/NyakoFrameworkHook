// -----------------------------------------------------------------------------
// Nyako SDK - minimal Java hook example
//
// Build:  scripts/build_plugin.ps1 hello
// Deploy: output/system/lib64/libNyako_hook_hello.so + hello.conf
//
// This example does three things:
//   1. Declares that it only applies to com.example.target.
//   2. Registers the embedded DEX (dex/) as a Java module.
//   3. Sets com.nyako.hello.Entry in the DEX as the entry point.
//
// The actual hook is implemented in dex/com/nyako/hello/Entry.java.
// -----------------------------------------------------------------------------
#include "nyako_simple_plugin.h"
#include "plugin_dex.h"

NYAKO_PLUGIN_DEFINE("Hello", 1, "com.example.target", "Minimal Java hook example")

int nyako_plugin_main(const char* process_name) {
    if (!nyako_match_package(process_name, "com.example.target")) return 1;

    // module_id must match the id in hello.conf and the external module
    // directory name.
    return nyako_load_java_module(
        nyako_example_hello_plugin_dex_data,
        nyako_example_hello_plugin_dex_len,
        "hello",
        reinterpret_cast<const void*>(&nyako_plugin_main),
        "com.nyako.hello.Entry",
        nullptr, 0);
}

NYAKO_PLUGIN_REGISTER()
