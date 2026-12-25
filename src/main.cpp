#include <mod/amlmod.h>

#include <GLES2/gl2.h>
#include <android/log.h>
#include <dlfcn.h>
#include <dirent.h>

#include <atomic>
#include <condition_variable>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <sys/stat.h>
#include <sys/types.h>

#define LOG_TAG "GTASA_ShaderCapture"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

MYMOD(net.bolsitamongus.gtasamali52, GTASA_MaliG52Shaders, 0.3.0, BolsitaMongus)
NEEDGAME(com.rockstargames.gtasa)

namespace {

using GlShaderSourceFn = void (*)(GLuint, GLsizei, const GLchar* const*, const GLint*);

constexpr size_t kMaxShaderSourceBytes = 1024 * 1024;
constexpr size_t kMaxShaderStrings = 256;
constexpr size_t kMaxQueuedDumps = 128;

struct DumpItem {
    unsigned long long sequence;
    GLuint shader;
    GLsizei sourceCount;
    std::string source;
};

GlShaderSourceFn g_originalGlShaderSource = nullptr;

std::atomic<unsigned long long> g_nextDumpId{1};
std::atomic<bool> g_workerRunning{false};
std::atomic<bool> g_hookInstalled{false};

std::mutex g_queueMutex;
std::condition_variable g_queueCondition;
std::deque<DumpItem> g_dumpQueue;
std::thread g_dumpThread;

std::string g_dumpDirectory;
std::string g_logPath;
std::string g_profile = "MEDIUM";

bool IsValidProfile(const std::string& value) {
    return value == "LOW" || value == "MEDIUM" ||
           value == "HIGH" || value == "ULTRA";
}

std::string TrimAndUpper(std::string value) {
    size_t first = 0;
    while (first < value.size() &&
           std::isspace(static_cast<unsigned char>(value[first]))) {
        ++first;
    }

    size_t last = value.size();
    while (last > first &&
           std::isspace(static_cast<unsigned char>(value[last - 1]))) {
        --last;
    }

    value = value.substr(first, last - first);
    for (char& ch : value) {
        ch = static_cast<char>(
            std::toupper(static_cast<unsigned char>(ch)));
    }
    return value;
}

bool MakeDirectories(const std::string& path) {
    if (path.empty()) return false;

    std::string current;
    current.reserve(path.size());

    for (size_t i = 0; i < path.size(); ++i) {
        const char ch = path[i];
        current.push_back(ch);

        if (ch == '/' && current.size() == 1) continue;
        if (ch != '/' && i + 1 != path.size()) continue;

        while (current.size() > 1 && current.back() == '/') {
            current.pop_back();
        }

        if (mkdir(current.c_str(), 0775) != 0) {
            struct stat info {};
            if (stat(current.c_str(), &info) != 0 || !S_ISDIR(info.st_mode)) {
                return false;
            }
        }
    }

    struct stat info {};
    return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}

void AppendLog(const std::string& message) {
    if (g_logPath.empty()) return;

    FILE* file = std::fopen(g_logPath.c_str(), "ab");
    if (!file) {
        LOGE("Cannot open shader log: %s", g_logPath.c_str());
        return;
    }

    std::fprintf(file, "%s\n", message.c_str());
    std::fclose(file);
}

bool ReadProfileFile(const std::string& path, std::string* output,
                     bool iniFormat) {
    std::ifstream input(path.c_str(), std::ios::in);
    if (!input.is_open()) return false;

    std::string line;
    while (std::getline(input, line)) {
        std::string value = TrimAndUpper(line);
        if (value.empty() || value[0] == '#' || value[0] == ';' ||
            value[0] == '[') {
            continue;
        }

        if (iniFormat) {
            const size_t equal = value.find('=');
            if (equal == std::string::npos) continue;

            const std::string key = TrimAndUpper(value.substr(0, equal));
            if (key != "PROFILE") continue;

            value = TrimAndUpper(value.substr(equal + 1));
        }

        if (IsValidProfile(value)) {
            *output = value;
            return true;
        }
    }

    return false;
}

void LoadSelectedProfile(const char* androidFilesPath) {
    g_profile = "MEDIUM";

    const std::string root(androidFilesPath ? androidFilesPath : "");
    if (root.empty()) {
        LOGE("AML Android data path is unavailable; profile defaults to MEDIUM");
        return;
    }

    const std::string profileTxt = root + "/profile.txt";
    const std::string packagedProfileTxt = root + "/shaders/profile.txt";
    const std::string settingsIni = root + "/settings.ini";

    if (ReadProfileFile(profileTxt, &g_profile, false) ||
        ReadProfileFile(packagedProfileTxt, &g_profile, false) ||
        ReadProfileFile(settingsIni, &g_profile, true)) {
        LOGI("Selected graphics profile: %s", g_profile.c_str());
    } else {
        LOGI("No valid profile found; using MEDIUM");
    }
}

bool ReconstructShaderSource(GLsizei count,
                             const GLchar* const* strings,
                             const GLint* lengths,
                             std::string* output) {
    if (!output || count < 0 ||
        static_cast<size_t>(count) > kMaxShaderStrings) {
        return false;
    }

    output->clear();

    if (count == 0) return true;
    if (!strings) return false;

    for (GLsizei i = 0; i < count; ++i) {
        const GLchar* part = strings[i];
        if (!part) continue;

        size_t partLength = 0;
        if (lengths != nullptr) {
            if (lengths[i] >= 0) {
                partLength = static_cast<size_t>(lengths[i]);
            } else {
                partLength = std::strlen(part);
            }
        } else {
            partLength = std::strlen(part);
        }

        if (partLength > kMaxShaderSourceBytes ||
            output->size() > kMaxShaderSourceBytes - partLength) {
            return false;
        }

        output->append(part, partLength);
    }

    return true;
}

void QueueShaderDump(GLuint shader, GLsizei count,
                     const GLchar* const* strings, const GLint* lengths) {
    DumpItem item {};
    item.sequence = g_nextDumpId.fetch_add(1, std::memory_order_relaxed);
    item.shader = shader;
    item.sourceCount = count;

    if (!ReconstructShaderSource(count, strings, lengths, &item.source)) {
        LOGE("Shader %u: source reconstruction failed or exceeded size limit",
             static_cast<unsigned>(shader));
        return;
    }

    {
        std::lock_guard<std::mutex> lock(g_queueMutex);
        if (g_dumpQueue.size() >= kMaxQueuedDumps) {
            LOGE("Shader dump queue full; dropping shader %u",
                 static_cast<unsigned>(shader));
            return;
        }
        g_dumpQueue.emplace_back(std::move(item));
    }

    g_queueCondition.notify_one();
}

void DumpWorker() {
    while (g_workerRunning.load(std::memory_order_acquire)) {
        DumpItem item;

        {
            std::unique_lock<std::mutex> lock(g_queueMutex);
            g_queueCondition.wait(lock, [] {
                return !g_dumpQueue.empty() ||
                       !g_workerRunning.load(std::memory_order_acquire);
            });

            if (g_dumpQueue.empty()) {
                continue;
            }

            item = std::move(g_dumpQueue.front());
            g_dumpQueue.pop_front();
        }

        char filename[64];
        std::snprintf(filename, sizeof(filename), "shader_%06llu.glsl",
                      item.sequence);

        const std::string fullPath = g_dumpDirectory + "/" + filename;
        FILE* output = std::fopen(fullPath.c_str(), "wb");

        if (!output) {
            char message[256];
            std::snprintf(message, sizeof(message),
                          "ERROR open_failed file=%s shader=%u",
                          fullPath.c_str(),
                          static_cast<unsigned>(item.shader));
            AppendLog(message);
            continue;
        }

        const size_t written = std::fwrite(
            item.source.data(), 1, item.source.size(), output);
        const bool writeOk = written == item.source.size() &&
                             std::fflush(output) == 0;
        std::fclose(output);

        char logLine[320];
        std::snprintf(
            logLine, sizeof(logLine),
            "%s id=%llu shader=%u parts=%d bytes=%u file=%s",
            writeOk ? "DUMP_OK" : "DUMP_PARTIAL",
            item.sequence,
            static_cast<unsigned>(item.shader),
            static_cast<int>(item.sourceCount),
            static_cast<unsigned>(written),
            filename);

        AppendLog(logLine);
        if (!writeOk) {
            LOGE("Incomplete shader dump: %s", fullPath.c_str());
        }
    }

    // Drain already queued items before the worker exits.
    for (;;) {
        DumpItem item;
        {
            std::lock_guard<std::mutex> lock(g_queueMutex);
            if (g_dumpQueue.empty()) break;
            item = std::move(g_dumpQueue.front());
            g_dumpQueue.pop_front();
        }

        char filename[64];
        std::snprintf(filename, sizeof(filename), "shader_%06llu.glsl",
                      item.sequence);
        const std::string fullPath = g_dumpDirectory + "/" + filename;

        FILE* output = std::fopen(fullPath.c_str(), "wb");
        if (output) {
            std::fwrite(item.source.data(), 1, item.source.size(), output);
            std::fclose(output);
        }
    }
}

void GlShaderSourceHook(GLuint shader, GLsizei count,
                        const GLchar* const* strings, const GLint* lengths) {
    // Capture a copy before forwarding. Never modify the game's input buffers.
    QueueShaderDump(shader, count, strings, lengths);

    if (g_originalGlShaderSource) {
        g_originalGlShaderSource(shader, count, strings, lengths);
    }
}

void InitializeDumpSequence() {
    unsigned long long highest = 0;
    DIR* directory = opendir(g_dumpDirectory.c_str());
    if (directory) {
        struct dirent* entry = nullptr;
        while ((entry = readdir(directory)) != nullptr) {
            unsigned long long id = 0;
            char trailing = '\\0';
            if (std::sscanf(entry->d_name, "shader_%llu.glsl%c", &id, &trailing) == 1 &&
                id > highest) {
                highest = id;
            }
        }
        closedir(directory);
    }
    g_nextDumpId.store(highest + 1, std::memory_order_relaxed);
}

bool StartDumpWorker() {
    if (g_workerRunning.exchange(true, std::memory_order_acq_rel)) {
        return true;
    }

    try {
        g_dumpThread = std::thread(DumpWorker);
    } catch (...) {
        g_workerRunning.store(false, std::memory_order_release);
        LOGE("Could not start shader dump worker thread");
        return false;
    }

    return true;
}

void StopDumpWorker() {
    if (!g_workerRunning.exchange(false, std::memory_order_acq_rel)) {
        return;
    }

    g_queueCondition.notify_all();
    if (g_dumpThread.joinable()) {
        g_dumpThread.join();
    }
}

bool InstallShaderSourceHook() {
    if (!aml) {
        LOGE("AML interface unavailable");
        return false;
    }

    void* gameHandle = aml->GetLibHandle("libGTASA.so");
    if (!gameHandle) {
        LOGE("Could not obtain libGTASA.so handle");
        return false;
    }

    // Resolve the GLES entry point used by the game's PLT relocation.
    void* glAddress = dlsym(RTLD_DEFAULT, "glShaderSource");
    if (!glAddress) {
        void* glesHandle = dlopen("libGLESv2.so", RTLD_NOW);
        if (glesHandle) {
            glAddress = dlsym(glesHandle, "glShaderSource");
        }
    }

    if (!glAddress) {
        LOGE("Could not resolve glShaderSource from GLESv2");
        return false;
    }

    const bool hooked = aml->HookPLT(
        gameHandle,
        glAddress,
        reinterpret_cast<void**>(&g_originalGlShaderSource));

    if (!hooked || !g_originalGlShaderSource) {
        LOGE("HookPLT failed: libGTASA.so may not contain a glShaderSource PLT relocation");
        g_originalGlShaderSource = nullptr;
        return false;
    }

    g_hookInstalled.store(true, std::memory_order_release);
    LOGI("glShaderSource PLT hook installed successfully");
    return true;
}

} // namespace

ON_MOD_LOAD() {
    if (!aml) {
        LOGE("AML interface is unavailable");
        return;
    }

    const char* filesPath = aml->GetAndroidDataPath();
    if (!filesPath || !*filesPath) {
        LOGE("GetAndroidDataPath returned an empty path");
        return;
    }

    LoadSelectedProfile(filesPath);

    g_dumpDirectory = std::string(filesPath) + "/shader_dump";
    g_logPath = g_dumpDirectory + "/shader_log.txt";

    if (!MakeDirectories(g_dumpDirectory)) {
        LOGE("Could not create shader dump directory: %s",
             g_dumpDirectory.c_str());
        return;
    }

    char startupLine[256];
    std::snprintf(startupLine, sizeof(startupLine),
                  "START profile=%s directory=%s",
                  g_profile.c_str(), g_dumpDirectory.c_str());
    AppendLog(startupLine);

    InitializeDumpSequence();

    if (!StartDumpWorker()) {
        AppendLog("ERROR dump_worker_start_failed");
        return;
    }

    if (!InstallShaderSourceHook()) {
        AppendLog("ERROR glShaderSource_hook_install_failed");
        StopDumpWorker();
        return;
    }

    // HookPLT exposes no removal token. Keep the capture worker alive for
    // the lifetime of the game process.
    if (g_dumpThread.joinable()) {
        g_dumpThread.detach();
    }

    char success[128];
    std::snprintf(success, sizeof(success),
                  "Shader capture active; profile=%s", g_profile.c_str());
    LOGI("%s", success);
    aml->ShowToast(false, "%s", success);
}

