NYAKO_SDK_DIR := $(abspath $(call my-dir)/..)

# ---------------------------------------------------------------------------
# Prebuilt Nyako core. Plugin development does NOT compile the core.
# The SDK ships arm64-v8a/libnyako_core.so as the only core artifact.
# ---------------------------------------------------------------------------
include $(CLEAR_VARS)
LOCAL_PATH := $(NYAKO_SDK_DIR)
LOCAL_MODULE := nyako_core
LOCAL_SRC_FILES := prebuilt/$(TARGET_ARCH_ABI)/libnyako_core.so
LOCAL_EXPORT_C_INCLUDES := $(NYAKO_SDK_DIR)/include
include $(PREBUILT_SHARED_LIBRARY)

# ---------------------------------------------------------------------------
# Auto-discover example plugins. A plugin directory must be named
# libNyako_* and contain Android.mk; LOCAL_MODULE must produce
# libNyako_hook_*.so.
# ---------------------------------------------------------------------------
PLUGIN_MKS := $(wildcard $(NYAKO_SDK_DIR)/plugins/libNyako_*/Android.mk)
$(foreach mk,$(PLUGIN_MKS),\
    $(eval include $(CLEAR_VARS)) \
    $(eval LOCAL_PATH := $(dir $(mk))) \
    $(eval include $(mk)) \
)
