#include "mod/amlmod.h"

#include <android/log.h>
#include <dirent.h>
#include <errno.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>

#define LOG_TAG "GTASA-ShaderReader"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

MYMOD(net.bolsitamongus.gtasa.shaderreader, GTASA Shader Reader, 1.1.0, Community)

namespace {
std::unordered_map<std::string, std::string> g_shaderSources;
size_t g_totalBytes = 0;
size_t g_overriddenShaders = 0;
constexpr size_t kMaxShaderBytes = 1024 * 1024;
constexpr size_t kMaxTotalBytes = 8 * 1024 * 1024;

bool HasGlslExtension(const char* name) {
    if (!name) return false;
    const size_t len = std::strlen(name);
    return len >= 5 && std::strcmp(name + len - 5, ".glsl") == 0;
}

bool ReadShaderFile(const std::string& fullPath, const std::string& key) {
    FILE* file = std::fopen(fullPath.c_str(), "rb");
    if (!file) {
        LOGW("Cannot open %s (errno=%d)", fullPath.c_str(), errno);
        return false;
    }
    if (std::fseek(file, 0, SEEK_END) != 0) {
        std::fclose(file);
        return false;
    }
    const long fileSize = std::ftell(file);
    if (fileSize <= 0 || static_cast<size_t>(fileSize) > kMaxShaderBytes ||
        g_totalBytes + static_cast<size_t>(fileSize) > kMaxTotalBytes) {
        LOGW("Skipped shader with invalid/oversized length: %s", fullPath.c_str());
        std::fclose(file);
        return false;
    }
    std::rewind(file);
    std::string source(static_cast<size_t>(fileSize), '\0');
    const size_t readCount = std::fread(&source[0], 1, source.size(), file);
    std::fclose(file);
    if (readCount != source.size()) {
        LOGW("Incomplete read: %s", fullPath.c_str());
        return false;
    }
    g_totalBytes += source.size();
    g_shaderSources[key] = std::move(source);
    LOGI("Read shader: %s (%zu bytes)", key.c_str(), readCount);
    return true;
}

void ReadShaderDirectory(const std::string& root, const char* folder) {
    const std::string directoryPath = root + "/" + folder;
    DIR* directory = opendir(directoryPath.c_str());
    if (!directory) {
        LOGW("Shader directory not found: %s", directoryPath.c_str());
        return;
    }
    while (dirent* entry = readdir(directory)) {
        if (entry->d_name[0] == '.') continue;
        if (entry->d_type != DT_REG && entry->d_type != DT_UNKNOWN) continue;
        if (!HasGlslExtension(entry->d_name)) continue;
        const std::string name(entry->d_name);
        ReadShaderFile(directoryPath + "/" + name, std::string(folder) + "/" + name);
    }
    closedir(directory);
}

// GTA SA 2.00 exposes these built-in shader source pointers. Replacing the
// pointed-to source avoids code patches and keeps the original library intact.
bool OverrideGameShader(void* gameHandle, const char* gameSymbol,
                        const char* shaderKey) {
    const auto source = g_shaderSources.find(shaderKey);
    if (source == g_shaderSources.end()) {
        LOGW("No custom source for %s (%s)", gameSymbol, shaderKey);
        return false;
    }

    const uintptr_t symbolAddress = aml->GetSym(gameHandle, gameSymbol);
    if (!symbolAddress) {
        LOGW("Game shader symbol not exported: %s", gameSymbol);
        return false;
    }

    const char** gameShaderSource =
        reinterpret_cast<const char**>(symbolAddress);
    *gameShaderSource = source->second.c_str();
    ++g_overriddenShaders;
    LOGI("Connected %s -> %s", shaderKey, gameSymbol);
    return true;
}

void ConnectBuiltInShaders() {
    void* gameHandle = aml->GetLibHandle("libGTASA.so");
    if (!gameHandle) {
        LOGE("libGTASA.so handle unavailable; shader files were only cached.");
        return;
    }

    // These are the four shader slots supplied by the current asset pack.
    OverrideGameShader(gameHandle, "gradingPShader",
                       "fragment/grading.glsl");
    OverrideGameShader(gameHandle, "shadowResolvePShader",
                       "fragment/shadowResolve.glsl");
    OverrideGameShader(gameHandle, "contrastVShader",
                       "vertex/contrast.glsl");
    OverrideGameShader(gameHandle, "contrastPShader",
                       "fragment/contrast.glsl");

    LOGI("Shader source connection complete: %zu/%zu slots connected.",
         g_overriddenShaders, static_cast<size_t>(4));
}
}

ON_MOD_LOAD() {
    LOGI("Starting AML shader loader; no profiles and no libGTASA.so patching.");
    if (!aml) {
        LOGE("AML interface is unavailable.");
        return;
    }
    const char* androidDataPath = aml->GetAndroidDataPath();
    if (!androidDataPath || !androidDataPath[0]) {
        LOGE("AML did not provide Android data path.");
        return;
    }

    const std::string shaderRoot = std::string(androidDataPath) + "/shaders";
    ReadShaderDirectory(shaderRoot, "vertex");
    ReadShaderDirectory(shaderRoot, "fragment");
    LOGI("Read complete: %zu files, %zu bytes cached.",
         g_shaderSources.size(), g_totalBytes);

    ConnectBuiltInShaders();
}

// Read-only accessors retained for diagnostics and future extensions.
extern "C" __attribute__((visibility("default")))
const char* GTASA_GetShaderSource(const char* relativePath) {
    if (!relativePath) return nullptr;
    const auto it = g_shaderSources.find(relativePath);
    return it == g_shaderSources.end() ? nullptr : it->second.c_str();
}

extern "C" __attribute__((visibility("default")))
unsigned int GTASA_GetLoadedShaderCount() {
    return static_cast<unsigned int>(g_shaderSources.size());
}

extern "C" __attribute__((visibility("default")))
unsigned int GTASA_GetConnectedShaderCount() {
    return static_cast<unsigned int>(g_overriddenShaders);
}
