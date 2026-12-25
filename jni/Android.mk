LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := GTASAMaliG52Shaders
LOCAL_SRC_FILES := ../src/main.cpp
LOCAL_C_INCLUDES := $(LOCAL_PATH)/../third_party/AML
LOCAL_CPPFLAGS += -std=c++17 -O2 -fexceptions -mfloat-abi=softfp
LOCAL_LDLIBS += -llog -landroid -ldl
include $(BUILD_SHARED_LIBRARY)
