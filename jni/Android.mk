LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)

LOCAL_MODULE := GTASAMaliG52Shaders
LOCAL_CPP_EXTENSION := .cpp .cc
LOCAL_SRC_FILES := ../src/main.cpp

# Public AML SDK headers: mod/amlmod.h and include/mod/iaml.h
LOCAL_C_INCLUDES := \
    $(LOCAL_PATH)/../third_party/AML \
    $(LOCAL_PATH)/../third_party/AML/include

LOCAL_CPPFLAGS += -std=c++17 -O2 -fexceptions -frtti -mfloat-abi=softfp
LOCAL_CFLAGS += -O2 -DNDEBUG -mfloat-abi=softfp
LOCAL_LDLIBS += -llog -landroid -ldl

include $(BUILD_SHARED_LIBRARY)
