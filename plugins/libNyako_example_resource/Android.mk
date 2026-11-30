LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := Nyako_hook_resource
LOCAL_SRC_FILES := nyako_resource.cpp
LOCAL_C_INCLUDES := $(LOCAL_PATH)/../../include $(LOCAL_PATH)
LOCAL_CPPFLAGS := -std=c++17 -O2 -fvisibility=hidden
LOCAL_LDLIBS := -llog -ldl
LOCAL_SHARED_LIBRARIES := nyako_core
include $(BUILD_SHARED_LIBRARY)
