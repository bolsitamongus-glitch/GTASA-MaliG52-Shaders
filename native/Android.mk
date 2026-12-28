LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := gtasa_shader_reader
LOCAL_SRC_FILES := main.cpp
LOCAL_CPPFLAGS += -std=c++17 -O2 -fvisibility=hidden -Wall -Wextra
LOCAL_C_INCLUDES += $(LOCAL_PATH)
LOCAL_LDLIBS += -llog -ldl
include $(BUILD_SHARED_LIBRARY)
