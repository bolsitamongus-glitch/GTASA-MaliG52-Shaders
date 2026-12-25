#include <mod/amlmod.h>
#include <android/log.h>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <cstdint>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "GTASA_MaliG52", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "GTASA_MaliG52", __VA_ARGS__)

MYMOD(net.bolsitamongus.gtasamali52, GTASA_MaliG52Shaders, 0.1.0, BolsitaMongus)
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
        LOGI("profile.txt not found; using MEDIUM");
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

bool ReadWholeFile(const char* path, char* output, size_t capacity) {
    FILE* file = std::fopen(path, "rb");
    if (!file) return false;
    if (std::fseek(file, 0, SEEK_END) != 0) {
        std::fclose(file);
        return false;
    }
    long size = std::ftell(file);
    if (size <= 0 || static_cast<unsigned long>(size) >= capacity) {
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
    return written > 0 && static_cast<size_t>(written) < outputSize;
}

bool LoadAllShaders(const char* root, const char* profile) {
    for (size_t i = 0; i < kShaderCount; ++i) {
        char path[kPathBytes];
        if (!ResolveShaderPath(root, profile, g_slots[i].relativePath, path, sizeof(path))) {
            LOGE("Shader path is too long: %s", g_slots[i].relativePath);
            return false;
        }
        if (!ReadWholeFile(path, g_slots[i].storage, kMaxShaderBytes)) {
            LOGE("Cannot read shader or file is empty/too large: %s", path);
            return false;
        }
        LOGI("Loaded %s (%u bytes)", g_slots[i].relativePath,
             static_cast<unsigned>(std::strlen(g_slots[i].storage)));
    }
    return true;
}

bool ResolveAllSymbols(void* gameHandle) {
    for (size_t i = 0; i < kShaderCount; ++i) {
        g_slots[i].symbolAddress = aml->GetSym(gameHandle, g_slots[i].symbol);
        if (!g_slots[i].symbolAddress) {
            LOGE("Missing exported game symbol: %s", g_slots[i].symbol);
            return false;
        }
    }
    return true;
}

void ApplyAllShaders() {
    for (size_t i = 0; i < kShaderCount; ++i) {
        const char** slot = reinterpret_cast<const char**>(g_slots[i].symbolAddress);
        g_slots[i].original = *slot;
    }
    for (size_t i = 0; i < kShaderCount; ++i) {
        const char** slot = reinterpret_cast<const char**>(g_slots[i].symbolAddress);
        *slot = g_slots[i].storage;
    }
    g_applied = true;
}

void RestoreOriginalShaders() {
    if (!g_applied) return;
    for (size_t i = 0; i < kShaderCount; ++i) {
        if (g_slots[i].symbolAddress) {
            const char** slot = reinterpret_cast<const char**>(g_slots[i].symbolAddress);
            *slot = g_slots[i].original;
        }
    }
    g_applied = false;
}
} // namespace

ON_MOD_LOAD() {
    LOGI("Starting AML shader replacement module");
    if (!aml) {
        LOGE("AML interface is unavailable");
        return;
    }

    const char* root = aml->GetAndroidDataPath();
    if (!root || !*root) {
        LOGE("AML did not provide the Android data path");
        return;
    }

    uintptr_t gameBase = aml->GetLib("libGTASA.so");
    void* gameHandle = aml->GetLibHandle("libGTASA.so");
    if (!gameBase || !gameHandle) {
        LOGE("libGTASA.so is not loaded");
        return;
    }

    char profile[16];
    ReadProfile(root, profile, sizeof(profile));
    LOGI("Selected profile: %s", profile);

    // Validate every file and symbol before changing any game pointer.
    if (!LoadAllShaders(root, profile) || !ResolveAllSymbols(gameHandle)) {
        LOGE("No shaders were applied; original game pointers remain unchanged");
        return;
    }

    ApplyAllShaders();
    LOGI("Applied all five shader sources for profile %s", profile);
}

ON_MOD_UNLOAD() {
    RestoreOriginalShaders();
    LOGI("Restored original shader pointers");
}
