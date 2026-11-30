APP_ABI := arm64-v8a
APP_PLATFORM := android-21
APP_STL := c++_static
APP_CPPFLAGS := -std=c++17 -frtti -fexceptions -march=armv8.3-a
APP_LDFLAGS := -Wl,-rpath-link=$(SYSROOT)/usr/lib
APP_OPTIM := release
APP_ALLOW_MISSING_DEPS := true
