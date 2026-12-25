#include <mod/amlmod.h>
#include <android/log.h>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <cstdint>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "GTASA_MaliG52", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "GTASA_MaliG52", __VA_ARGS__)

MYMOD(net.bolsitamongus.gtasamali52, GTASA_MaliG52Shaders, 0.2.0, BolsitaMongus)
NEEDGAME(com.rockstargames.gtasa)

namespace {
constexpr size_t kMaxShaderBytes = 64 * 1024;
constexpr size_t kPathBytes = 1024;
constexpr size_t kShaderCount = 5;

struct ShaderSlot {
    const char* symbol;
    const char* relativePath;
    char* storage;
    const char* original;
    uintptr_t symbolAddress;
};

char g_shaderStorage[kShaderCount][kMaxShaderBytes];
bool g_applied = false;
ShaderSlot g_slots[kShaderCount] = {
    {"blurPShader", "fragment/blur.glsl", g_shaderStorage[0], nullptr, 0},
    {"gradingPShader", "fragment/grading.glsl", g_shaderStorage[1], nullptr, 0},
    {"shadowResolvePShader", "fragment/shadowResolve.glsl", g_shaderStorage[2], nullptr, 0},
    {"contrastVShader", "vertex/contrast.glsl", g_shaderStorage[3], nullptr, 0},
    {"contrastPShader", "fragment/contrast.glsl", g_shaderStorage[4], nullptr, 0},
};

void Notify(const char* message) {
    LOGI("%s", message);
    if (aml) aml->ShowToast(false, "%s", message);
}

bool IsProfileName(const char* value) {
    return std::strcmp(value, "LOW") == 0 ||
           std::strcmp(value, "MEDIUM") == 0 ||
           std::strcmp(value, "HIGH") == 0 ||
           std::strcmp(value, "ULTRA") == 0;
}

void ReadProfile(const char* root, char* output, size_t outputSize) {
    std::snprintf(output, outputSize, "%s", "MEDIUM");
    char path[kPathBytes];
    std::snprintf(path, sizeof(path), "%s/shaders/profile.txt", root);
    FILE* file = std::fopen(path, "rb");
    if (!file) {
        LOGI("profile.txt not found at %s; using MEDIUM", path);
        return;
    }
    char candidate[32] = {};
    if (std::fgets(candidate, sizeof(candidate), file)) {
        size_t length = std::strlen(candidate);
        while (length > 0 && std::isspace(static_cast<unsigned char>(candidate[length - 1]))) {
            candidate[--length] = '\0';
        }
        for (size_t i = 0; candidate[i]; ++i) {
            candidate[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(candidate[i])));
        }
        if (IsProfileName(candidate)) {
            std::snprintf(output, outputSize, "%s", candidate);
        } else {
            LOGE("Unknown profile '%s'; using MEDIUM", candidate);
        }
    }
    std::fclose(file);
}

bool ReadWholeFile(const char* path, char* output, size_t capacity, size_t* bytesRead) {
    FILE* file = std::fopen(path, "rb");
    if (!file) {
        LOGE("fopen failed for %s", path);
        return false;
    }
    if (std::fseek(file, 0, SEEK_END) != 0) {
        std::fclose(file);
        return false;
    }
    long size = std::ftell(file);
    if (size <= 0 || static_cast<unsigned long>(size) >= capacity) {
        LOGE("Invalid shader size %ld for %s", size, path);
        std::fclose(file);
        return false;
    }
    if (std::fseek(file, 0, SEEK_SET) != 0) {
        std::fclose(file);
        return false;
    }
    size_t readBytes = std::fread(output, 1, static_cast<size_t>(size), file);
    bool ok = readBytes == static_cast<size_t>(size) && std::ferror(file) == 0;
    std::fclose(file);
    if (!ok) return false;
    output[readBytes] = '\0';
    if (bytesRead) *bytesRead = readBytes;
    return true;
}

bool ResolveShaderPath(const char* root, const char* profile, const char* relative,
                       char* output, size_t outputSize) {
    int written = std::snprintf(output, outputSize,
        "%s/shaders/profiles/%s/%s", root, profile, relative);
    if (written > 0 && static_cast<size_t>(written) < outputSize) {
        FILE* test = std::fopen(output, "rb");
        if (test) {
            std::fclose(test);
            return true;
        }
    }
    written = std::snprintf(output, outputSize, "%s/shaders/%s", root, relative);
    if (written <= 0 || static_cast<size_t>(written) >= outputSize) return false;
    FILE* test = std::fopen(output, "rb");
    if (!test) return false;
    std::fclose(test);
    return true;
}

bool LoadAllShaders(const char* root, const char* profile) {
    for (size_t i = 0; i < kShaderCount; ++i) {
        char path[kPathBytes];
        if (!ResolveShaderPath(root, profile, g_slots[i].relativePath, path, sizeof(path))) {
            LOGE("Shader file missing: root=%s profile=%s relative=%s",
                 root, profile, g_slots[i].relativePath);
            return false;
        }
        size_t bytes = 0;
        if (!ReadWholeFile(path, g_slots[i].storage, kMaxShaderBytes, &bytes)) {
            LOGE("Cannot read shader: %s", path);
            return false;
        }
        LOGI("Loaded shader %s from %s (%u bytes)",
             g_slots[i].relativePath, path, static_cast<unsigned>(bytes));
    }
    return true;
}

bool ResolveAllSymbols(uintptr_t gameBase) {
    for (size_t i = 0; i < kShaderCount; ++i) {
        // GetSym accepts the mapped library base address. Do not pass a dlopen handle here.
        g_slots[i].symbolAddress = aml->GetSym(gameBase, g_slots[i].symbol);
        if (!g_slots[i].symbolAddress) {
            LOGE("Missing exported game symbol: %s", g_slots[i].symbol);
            return false;
        }
        LOGI("Resolved %s at 0x%08x", g_slots[i].symbol,
             static_cast<unsigned>(g_slots[i].symbolAddress));
    }
    return true;
}

bool ApplyAllShaders() {
    // Snapshot every original pointer before changing any of them.
    for (size_t i = 0; i < kShaderCount; ++i) {
        const char** slot = reinterpret_cast<const char**>(g_slots[i].symbolAddress);
        g_slots[i].original = *slot;
        if (!g_slots[i].original) {
            LOGE("Original shader pointer is null: %s", g_slots[i].symbol);
            return false;
        }
    }

    // Make the symbol storage pages writable using AML's memory helper.
    for (size_t i = 0; i < kShaderCount; ++i) {
        aml->Unprot(g_slots[i].symbolAddress, sizeof(uintptr_t));
    }
    for (size_t i = 0; i < kShaderCount; ++i) {
        const char** slot = reinterpret_cast<const char**>(g_slots[i].symbolAddress);
        *slot = g_slots[i].storage;
        if (*slot != g_slots[i].storage) {
            LOGE("Pointer write verification failed: %s", g_slots[i].symbol);
            for (size_t j = 0; j < i; ++j) {
                const char** previous = reinterpret_cast<const char**>(g_slots[j].symbolAddress);
                *previous = g_slots[j].original;
            }
            return false;
        }
    }
    g_applied = true;
    return true;
}

void RestoreOriginalShaders() {
    if (!g_applied) return;
    for (size_t i = 0; i < kShaderCount; ++i) {
        if (g_slots[i].symbolAddress && g_slots[i].original) {
            aml->Unprot(g_slots[i].symbolAddress, sizeof(uintptr_t));
            const char** slot = reinterpret_cast<const char**>(g_slots[i].symbolAddress);
            *slot = g_slots[i].original;
        }
    }
    g_applied = false;
}
} // namespace

ON_MOD_LOAD() {
    Notify("GTASA Mali-G52: module loaded; checking shaders");
    if (!aml) {
        LOGE("AML interface is unavailable");
        return;
    }

    const char* root = aml->GetAndroidDataPath();
    if (!root || !*root) {
        Notify("GTASA Mali-G52: AML data path unavailable");
        return;
    }
    LOGI("Shader data root: %s", root);

    const uintptr_t gameBase = aml->GetLib("libGTASA.so");
    if (!gameBase) {
        Notify("GTASA Mali-G52: libGTASA.so not found");
        return;
    }
    LOGI("libGTASA.so base: 0x%08x", static_cast<unsigned>(gameBase));

    char profile[16];
    ReadProfile(root, profile, sizeof(profile));
    LOGI("Selected profile: %s", profile);

    if (!LoadAllShaders(root, profile)) {
        Notify("GTASA Mali-G52: shader files missing; no changes applied");
        return;
    }
    if (!ResolveAllSymbols(gameBase)) {
        Notify("GTASA Mali-G52: shader symbols not found");
        return;
    }
    if (!ApplyAllShaders()) {
        Notify("GTASA Mali-G52: shader pointer replacement failed");
        return;
    }

    char success[96];
    std::snprintf(success, sizeof(success), "GTASA Mali-G52: 5 shader pointers replaced (%s)", profile);
    Notify(success);
}

ON_MOD_UNLOAD() {
    RestoreOriginalShaders();
    LOGI("Restored original shader pointers");
}
