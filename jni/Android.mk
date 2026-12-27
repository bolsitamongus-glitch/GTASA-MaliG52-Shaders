LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := MiModGrafico
LOCAL_SRC_FILES := main.cpp
LOCAL_C_INCLUDES := $(LOCAL_PATH)/include $(LOCAL_PATH)/mod
LOCAL_CPPFLAGS := -std=c++17 -O2 -fexceptions -frtti -Wall -Wextra -mfloat-abi=softfp -DNDEBUG
LOCAL_LDLIBS := -llog -ldl
include $(BUILD_SHARED_LIBRARY)
