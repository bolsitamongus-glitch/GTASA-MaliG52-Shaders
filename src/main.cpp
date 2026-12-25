#include <mod/amlmod.h>
#include <mod/logger.h>
#include <mod/config.h>

#include <GLES2/gl2.h>
#include <elf.h>
#include <link.h>

#include <atomic>
#include <cctype>
#include <condition_variable>
#include <cstdio>
#include <cstdarg>
#include <cerrno>
#include <cstring>
#include <deque>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <algorithm>

#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>

MYMODCFG(net.bolsitamongus.gtasamali52, GTASA_MaliG52_Shaders, 0.4.0, BolsitaMongus)
NEEDGAME(com.rockstargames.gtasa)

namespace {

using GlShaderSourceFn =
    void (*)(GLuint, GLsizei, const GLchar* const*, const GLint*);

constexpr size_t kMaxShaderBytes = 1024 * 1024;
constexpr size_t kMaxShaderParts = 256;
constexpr size_t kMaxQueuedDumps = 128;

struct DumpItem {
    unsigned long long id;
    GLuint shader;
    GLsizei parts;
    std::string source;
};

struct ModuleSearch {
    uintptr_t expectedBase;
    uintptr_t foundBase;
    const Elf32_Phdr* phdrs;
    Elf32_Half phnum;
};

GlShaderSourceFn g_originalGlShaderSource = nullptr;
std::atomic<unsigned long long> g_nextDumpId{1};
std::mutex g_queueMutex;
std::condition_variable g_queueCondition;
std::deque<DumpItem> g_dumpQueue;
std::thread g_dumpThread;
std::atomic<bool> g_workerRunning{false};

std::string g_filesPath;
std::string g_dumpDirectory;
std::string g_logPath;
std::string g_profile = "MEDIUM";
bool g_dumpEnabled = false;
GlShaderSourceFn g_originalGlesShaderSource = nullptr;

bool IsValidProfile(const std::string& value) {
    return value == "LOW" || value == "MEDIUM" ||
           value == "HIGH" || value == "ULTRA";
}

std::string TrimUpper(std::string value) {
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
        current.push_back(path[i]);

        if (path[i] == '/' && current.size() == 1) continue;
        if (path[i] != '/' && i + 1 != path.size()) continue;

        while (current.size() > 1 && current.back() == '/') {
            current.pop_back();
        }

        if (mkdir(current.c_str(), 0775) != 0) {
            struct stat st {};
            if (stat(current.c_str(), &st) != 0 || !S_ISDIR(st.st_mode)) {
                return false;
            }
        }
    }

    struct stat st {};
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

void AppendLog(const char* format, ...) {
    if (g_logPath.empty()) return;

    FILE* file = std::fopen(g_logPath.c_str(), "ab");
    if (!file) return;

    char line[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(line, sizeof(line), format, args);
    va_end(args);

    std::fprintf(file, "%s\n", line);
    std::fclose(file);
}

bool ReadProfileFile(const std::string& path, std::string* result,
                     bool iniFormat) {
    std::ifstream input(path.c_str());
    if (!input.is_open()) return false;

    std::string line;
    while (std::getline(input, line)) {
        std::string value = TrimUpper(line);

        if (value.empty() || value[0] == '#' || value[0] == ';' ||
            value[0] == '[') {
            continue;
        }

        if (iniFormat) {
            const size_t equal = value.find('=');
            if (equal == std::string::npos) continue;

            const std::string key = TrimUpper(value.substr(0, equal));
            if (key != "PROFILE") continue;

            value = TrimUpper(value.substr(equal + 1));
        }

        if (IsValidProfile(value)) {
            *result = value;
            return true;
        }
    }

    return false;
}

bool ReadDumpSetting(const std::string& path) {
    std::ifstream input(path.c_str());
    std::string line;
    while (std::getline(input, line)) {
        std::string value = TrimUpper(line);
        const size_t equal = value.find('=');
        if (equal == std::string::npos) continue;
        if (TrimUpper(value.substr(0, equal)) == "DUMPSHADERS") {
            value = TrimUpper(value.substr(equal + 1));
            return value == "1" || value == "TRUE" || value == "YES" || value == "ON";
        }
    }
    return false;
}

void LoadProfile() {
    // AML's MYMODCFG profile is the fallback; files/profile.txt overrides it.
    if (cfg) {
        const char* configured = cfg->GetString("Profile", "MEDIUM", "Graphics");
        if (configured) {
            const std::string value = TrimUpper(configured);
            if (IsValidProfile(value)) g_profile = value;
        }
    }

    const std::string profileTxt = g_filesPath + "/profile.txt";
    const std::string packagedProfile = g_filesPath + "/shaders/profile.txt";
    const std::string settingsIni = g_filesPath + "/settings.ini";

    std::string fileProfile;
    if (ReadProfileFile(profileTxt, &fileProfile, false) ||
        ReadProfileFile(packagedProfile, &fileProfile, false) ||
        ReadProfileFile(settingsIni, &fileProfile, true)) {
        g_profile = fileProfile;
    }

    if (cfg) {
        ConfigEntry* entry = cfg->Bind("Profile", g_profile.c_str(), "Graphics");
        if (entry) delete entry;
        cfg->Save();
    }

    logger->Info("Graphics profile selected: %s", g_profile.c_str());
}

bool ReconstructShaderSource(GLsizei count,
                             const GLchar* const* strings,
                             const GLint* lengths,
                             std::string* output) {
    if (!output || count < 0 ||
        static_cast<size_t>(count) > kMaxShaderParts) {
        return false;
    }

    output->clear();
    if (count == 0) return true;
    if (!strings) return false;

    for (GLsizei i = 0; i < count; ++i) {
        const GLchar* part = strings[i];
        if (!part) return false;

        size_t partLength = 0;
        if (lengths && lengths[i] >= 0) {
            partLength = static_cast<size_t>(lengths[i]);
        } else {
            partLength = strnlen(part, kMaxShaderBytes + 1);
            if (partLength > kMaxShaderBytes) return false;
        }

        if (partLength > kMaxShaderBytes ||
            output->size() > kMaxShaderBytes - partLength) {
            return false;
        }

        // append(ptr, len) preserves explicit lengths and embedded NUL bytes.
        output->append(part, partLength);
    }

    return true;
}

void QueueShaderDump(GLuint shader, GLsizei count,
                     const GLchar* const* strings, const GLint* lengths) {
    DumpItem item {};
    item.id = g_nextDumpId.fetch_add(1, std::memory_order_relaxed);
    item.shader = shader;
    item.parts = count;

    if (!ReconstructShaderSource(count, strings, lengths, &item.source)) {
        return;
    }

    {
        std::lock_guard<std::mutex> lock(g_queueMutex);
        if (g_dumpQueue.size() >= kMaxQueuedDumps) {
            return;
        }
        g_dumpQueue.emplace_back(std::move(item));
    }

    g_queueCondition.notify_one();
}

void DumpWorker() {
    for (;;) {
        DumpItem item;

        {
            std::unique_lock<std::mutex> lock(g_queueMutex);
            g_queueCondition.wait(lock, [] {
                return !g_dumpQueue.empty() ||
                       !g_workerRunning.load(std::memory_order_acquire);
            });

            if (g_dumpQueue.empty() &&
                !g_workerRunning.load(std::memory_order_acquire)) {
                return;
            }

            if (g_dumpQueue.empty()) continue;
            item = std::move(g_dumpQueue.front());
            g_dumpQueue.pop_front();
        }

        char filename[64];
        std::snprintf(filename, sizeof(filename), "shader_%06llu.glsl", item.id);
        const std::string fullPath = g_dumpDirectory + "/" + filename;

        FILE* file = std::fopen(fullPath.c_str(), "wb");
        if (!file) {
            AppendLog("DUMP_ERROR id=%llu shader=%u errno=%d",
                      item.id, static_cast<unsigned>(item.shader), errno);
            continue;
        }

        const size_t written =
            std::fwrite(item.source.data(), 1, item.source.size(), file);
        const bool ok = written == item.source.size() &&
                        std::fflush(file) == 0;
        std::fclose(file);

        AppendLog("%s id=%llu shader=%u parts=%d bytes=%u file=%s",
                  ok ? "DUMP_OK" : "DUMP_PARTIAL",
                  item.id, static_cast<unsigned>(item.shader),
                  static_cast<int>(item.parts),
                  static_cast<unsigned>(written), filename);
    }
}

void StartDumpWorker() {
    if (g_workerRunning.exchange(true, std::memory_order_acq_rel)) return;

    try {
        g_dumpThread = std::thread(DumpWorker);
    } catch (...) {
        g_workerRunning.store(false, std::memory_order_release);
        logger->Error("Unable to start shader dump worker");
    }
}

void StopDumpWorker() {
    if (!g_workerRunning.exchange(false, std::memory_order_acq_rel)) return;
    g_queueCondition.notify_all();
    if (g_dumpThread.joinable()) g_dumpThread.join();
}

void InitializeDumpSequence() {
    unsigned long long highest = 0;
    DIR* directory = opendir(g_dumpDirectory.c_str());
    if (directory) {
        struct dirent* entry = nullptr;
        while ((entry = readdir(directory)) != nullptr) {
            unsigned long long id = 0;
            char trailing = '\0';
            if (std::sscanf(entry->d_name, "shader_%llu.glsl%c", &id, &trailing) == 1 &&
                id > highest) {
                highest = id;
            }
        }
        closedir(directory);
    }

    g_nextDumpId.store(highest + 1, std::memory_order_relaxed);
}

int FindGameModule(struct dl_phdr_info* info, size_t, void* opaque) {
    ModuleSearch* search = static_cast<ModuleSearch*>(opaque);
    if (!info || !search) return 0;

    const char* name = info->dlpi_name ? info->dlpi_name : "";
    const bool nameMatches = std::strstr(name, "libGTASA.so") != nullptr;
    const bool baseMatches =
        search->expectedBase != 0 &&
        static_cast<uintptr_t>(info->dlpi_addr) == search->expectedBase;

    if (!nameMatches && !baseMatches) return 0;
    if (search->expectedBase && !baseMatches) return 0;

    search->foundBase = static_cast<uintptr_t>(info->dlpi_addr);
    search->phdrs = info->dlpi_phdr;
    search->phnum = info->dlpi_phnum;
    return 1;
}

uintptr_t ResolveDynamicPointer(uintptr_t base, Elf32_Addr value) {
    const uintptr_t pointer = static_cast<uintptr_t>(value);
    return pointer < base ? base + pointer : pointer;
}

bool FindGlShaderSourcePltSlot(uintptr_t gameBase, uintptr_t* slotAddress) {
    if (!gameBase || !slotAddress) return false;

    ModuleSearch module {};
    module.expectedBase = gameBase;
    dl_iterate_phdr(FindGameModule, &module);

    if (!module.phdrs || !module.foundBase) {
        logger->Error("Could not enumerate libGTASA.so program headers");
        return false;
    }

    const Elf32_Dyn* dynamic = nullptr;
    for (Elf32_Half i = 0; i < module.phnum; ++i) {
        const Elf32_Phdr& phdr = module.phdrs[i];
        if (phdr.p_type == PT_DYNAMIC) {
            dynamic = reinterpret_cast<const Elf32_Dyn*>(
                module.foundBase + phdr.p_vaddr);
            break;
        }
    }

    if (!dynamic) {
        logger->Error("libGTASA.so has no PT_DYNAMIC segment");
        return false;
    }

    uintptr_t symtabAddress = 0;
    uintptr_t strtabAddress = 0;
    uintptr_t jumpRelAddress = 0;
    size_t jumpRelSize = 0;
    Elf32_Sword pltRelType = 0;

    for (size_t i = 0; i < 4096 && dynamic[i].d_tag != DT_NULL; ++i) {
        switch (dynamic[i].d_tag) {
            case DT_SYMTAB:
                symtabAddress = ResolveDynamicPointer(
                    module.foundBase, dynamic[i].d_un.d_ptr);
                break;
            case DT_STRTAB:
                strtabAddress = ResolveDynamicPointer(
                    module.foundBase, dynamic[i].d_un.d_ptr);
                break;
            case DT_JMPREL:
                jumpRelAddress = ResolveDynamicPointer(
                    module.foundBase, dynamic[i].d_un.d_ptr);
                break;
            case DT_PLTRELSZ:
                jumpRelSize = static_cast<size_t>(dynamic[i].d_un.d_val);
                break;
            case DT_PLTREL:
                pltRelType = static_cast<Elf32_Sword>(dynamic[i].d_un.d_val);
                break;
            default:
                break;
        }
    }

    if (!symtabAddress || !strtabAddress ||
        !jumpRelAddress || !jumpRelSize) {
        logger->Error("libGTASA.so is missing required PLT relocation tables");
        return false;
    }

    const Elf32_Sym* symbols =
        reinterpret_cast<const Elf32_Sym*>(symtabAddress);
    const char* strings = reinterpret_cast<const char*>(strtabAddress);

    if (pltRelType == DT_REL) {
        const Elf32_Rel* rel =
            reinterpret_cast<const Elf32_Rel*>(jumpRelAddress);
        const size_t count = jumpRelSize / sizeof(Elf32_Rel);

        for (size_t i = 0; i < count; ++i) {
            const unsigned type = ELF32_R_TYPE(rel[i].r_info);
            if (type != R_ARM_JUMP_SLOT && type != R_ARM_GLOB_DAT) continue;

            const unsigned symbolIndex = ELF32_R_SYM(rel[i].r_info);
            const char* symbolName = strings + symbols[symbolIndex].st_name;
            if (std::strcmp(symbolName, "glShaderSource") == 0) {
                *slotAddress = module.foundBase + rel[i].r_offset;
                return true;
            }
        }
    } else if (pltRelType == DT_RELA) {
        const Elf32_Rela* rel =
            reinterpret_cast<const Elf32_Rela*>(jumpRelAddress);
        const size_t count = jumpRelSize / sizeof(Elf32_Rela);

        for (size_t i = 0; i < count; ++i) {
            const unsigned type = ELF32_R_TYPE(rel[i].r_info);
            if (type != R_ARM_JUMP_SLOT && type != R_ARM_GLOB_DAT) continue;

            const unsigned symbolIndex = ELF32_R_SYM(rel[i].r_info);
            const char* symbolName = strings + symbols[symbolIndex].st_name;
            if (std::strcmp(symbolName, "glShaderSource") == 0) {
                *slotAddress = module.foundBase + rel[i].r_offset;
                return true;
            }
        }
    }

    logger->Error("No glShaderSource PLT relocation found in libGTASA.so");
    return false;
}


void GlesShaderSourceHook(GLuint shader, GLsizei count,
                          const GLchar* const* strings, const GLint* lengths) {
    if (g_dumpEnabled) QueueShaderDump(shader, count, strings, lengths);
    if (g_originalGlesShaderSource)
        g_originalGlesShaderSource(shader, count, strings, lengths);
}

void GlShaderSourceHook(GLuint shader, GLsizei count,
                        const GLchar* const* strings, const GLint* lengths) {
    // Copy before forwarding; original OpenGL arguments remain untouched.
    if (g_dumpEnabled) QueueShaderDump(shader, count, strings, lengths);

    if (g_originalGlShaderSource) {
        g_originalGlShaderSource(shader, count, strings, lengths);
    }
}

bool InstallShaderSourceHook() {
    const uintptr_t gameBase = aml->GetLib("libGTASA.so");
    if (!gameBase) {
        logger->Error("libGTASA.so was not found");
        return false;
    }

    uintptr_t pltSlot = 0;
    if (!FindGlShaderSourcePltSlot(gameBase, &pltSlot)) {
        return false;
    }

    const bool hooked = aml->HookPLT(
        reinterpret_cast<void*>(pltSlot),
        reinterpret_cast<void*>(&GlShaderSourceHook),
        reinterpret_cast<void**>(&g_originalGlShaderSource));

    if (!hooked || !g_originalGlShaderSource) {
        g_originalGlShaderSource = nullptr;
        logger->Error("AML HookPLT could not hook glShaderSource at %p",
                      reinterpret_cast<void*>(pltSlot));
        return false;
    }

    logger->Info("glShaderSource PLT hook installed at %p; original=%p",
                 reinterpret_cast<void*>(pltSlot),
                 reinterpret_cast<void*>(g_originalGlShaderSource));

    // Backup path for calls resolved with dlsym instead of the game's PLT.
    void* glesHandle = aml->GetLibHandle("libGLESv2.so");
    uintptr_t glesSymbol = glesHandle ? aml->GetSym(glesHandle, "glShaderSource") : 0;
    if (glesSymbol) {
        const bool directHooked = aml->Hook(reinterpret_cast<void*>(glesSymbol),
            reinterpret_cast<void*>(&GlesShaderSourceHook),
            reinterpret_cast<void**>(&g_originalGlesShaderSource));
        AppendLog("HOOK_GLES_EXPORT_%s address=%p",
                  directHooked && g_originalGlesShaderSource ? "OK" : "FAIL",
                  reinterpret_cast<void*>(glesSymbol));
        if (!directHooked || !g_originalGlesShaderSource)
            logger->Error("Direct GLES glShaderSource fallback failed");
    } else {
        AppendLog("HOOK_GLES_EXPORT_MISSING");
    }
    return true;
}

} // namespace

ON_MOD_LOAD() {
    logger->SetTag("GTASA MaliG52 Shaders");

    const char* filesPath = aml->GetAndroidDataPath();
    if (!filesPath || !*filesPath) {
        logger->Error("AML GetAndroidDataPath returned an empty path");
        return;
    }

    g_filesPath = filesPath;
    LoadProfile();
    g_dumpEnabled = ReadDumpSetting(g_filesPath + "/settings.ini");

    g_dumpDirectory = g_filesPath + "/shader_dump";
    g_logPath = g_dumpDirectory + "/shader_log.txt";

    if (!MakeDirectories(g_dumpDirectory)) {
        logger->Error("Cannot create shader dump directory: %s",
                      g_dumpDirectory.c_str());
        return;
    }

    InitializeDumpSequence();
    AppendLog("START profile=%s dump=%d files=%s", g_profile.c_str(),
              g_dumpEnabled ? 1 : 0, g_filesPath.c_str());

    if (g_dumpEnabled) {
        StartDumpWorker();
        if (!g_workerRunning.load(std::memory_order_acquire)) {
            AppendLog("ERROR dump_worker_start_failed");
            return;
        }
    }

    if (!InstallShaderSourceHook()) {
        AppendLog("ERROR glShaderSource_hook_install_failed");
        if (g_dumpEnabled) StopDumpWorker();
        return;
    }

    // AML keeps this module loaded for the game process; detach the worker
    // because HookPLT has no public unhook token in the AML interface.
    if (g_dumpEnabled && g_dumpThread.joinable()) g_dumpThread.detach();

    logger->Info("Shader hook active. Profile: %s; dump=%s", g_profile.c_str(), g_dumpEnabled ? "ON" : "OFF");
    aml->ShowToast(false, "Shader capture active: %s", g_profile.c_str());
}
