LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)

ifeq ($(TARGET_ARCH_ABI), armeabi-v7a)
    LOCAL_MODULE := GTASAMaliG52Shaders
else
    LOCAL_MODULE := GTASAMaliG52Shaders64
endif

LOCAL_CPP_EXTENSION := .cpp .cc
LOCAL_SRC_FILES := \
    ../src/main.cpp \
    ../third_party/AML/mod/logger.cpp \
    ../third_party/AML/mod/config.cpp

LOCAL_CFLAGS += -O2 -mfloat-abi=softfp -DNDEBUG
LOCAL_CPPFLAGS += -fexceptions -frtti -std=c++17 -std=c++17
LOCAL_C_INCLUDES += $(LOCAL_PATH)/../third_party/AML
LOCAL_LDLIBS += -llog -ldl

include $(BUILD_SHARED_LIBRARY)
