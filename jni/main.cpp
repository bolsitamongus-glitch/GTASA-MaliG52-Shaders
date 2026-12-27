#include <mod/amlmod.h>
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#include <string>
#include <algorithm>
#include <mutex>

MYMOD(net.bolsitamongus.mimodgrafico, MiModGrafico, 2.0, bolsitamongus)

namespace {
using FopenFn=FILE*(*)(const char*,const char*);
using OpenFn=int(*)(const char*,int,...);
using OpenAtFn=int(*)(int,const char*,int,...);
FopenFn realFopen=nullptr; OpenFn realOpen=nullptr; OpenAtFn realOpenAt=nullptr;
void* gameHandle=nullptr; std::string root; int logFd=-1;
std::mutex logMutex; thread_local bool inHook=false;
const char* dirs[]={"logs","texdb","data","shaders","textures"};

struct Guard { bool owns; Guard():owns(!inHook){if(owns)inHook=true;} ~Guard(){if(owns)inHook=false;} };

void Log(const char* fmt,...){
 if(logFd<0)return; char b[2048]; va_list a; va_start(a,fmt);
 int n=vsnprintf(b,sizeof(b)-2,fmt,a); va_end(a); if(n<0)return;
 if(n>(int)sizeof(b)-3)n=(int)sizeof(b)-3; b[n++]='\n';
 std::lock_guard<std::mutex> l(logMutex); const char* p=b;
 while(n>0){ssize_t w=write(logFd,p,(size_t)n);if(w<0){if(errno==EINTR)continue;break;}p+=w;n-=(int)w;}
}
bool Mkdirs(const std::string& p){
 if(p.empty())return false; std::string cur; size_t i=0;
 if(p[0]=='/'){cur="/";i=1;}
 while(i<p.size()){size_t e=p.find('/',i);if(e==std::string::npos)e=p.size();
  std::string part=p.substr(i,e-i);if(!part.empty()){
   if(!cur.empty()&&cur.back()!='/')cur+='/';cur+=part;
   if(mkdir(cur.c_str(),0775)&&errno!=EEXIST)return false;
   struct stat s{};if(stat(cur.c_str(),&s)||!S_ISDIR(s.st_mode))return false;
  }i=e+1;
 }return true;
}
bool HasDotDot(const std::string& p){
 size_t i=0;while(i<p.size()){size_t e=p.find('/',i);if(e==std::string::npos)e=p.size();
 if(p.compare(i,e-i,"..")==0)return true;i=e+1;}return false;
}
bool Supported(const std::string& p){
 const char* r[]={"texdb/","data/","shaders/","textures/"};
 for(auto x:r)if(p.compare(0,strlen(x),x)==0)return true;return false;
}
std::string Relative(const char* input){
 if(!input||!*input)return {};std::string p(input);std::replace(p.begin(),p.end(),'\\','/');
 if(p.compare(0,2,"./")==0)p.erase(0,2);if(HasDotDot(p))return {};
 if(p[0]!='/')return Supported(p)?p:std::string();
 const char* marks[]={"/texdb/","/data/","/shaders/","/textures/"};
 for(auto m:marks){size_t x=p.find(m);if(x!=std::string::npos){std::string r=p.substr(x+1);return Supported(r)?r:std::string();}}
 return {};
}
bool IsFile(const std::string& p){struct stat s{};return stat(p.c_str(),&s)==0&&S_ISREG(s.st_mode);}
std::string Replacement(const char* p){
 std::string r=Relative(p);if(r.empty()||root.empty())return {};
 // These generated files are not validated against the Android game's native formats.
 // Keep the game's original timecycle and visual-effects data to avoid grayscale/dark output.
 if(r=="data/timecyc.dat"||r=="data/visualfx.dat"){
  Log("[SAFE_SKIP] keeping original game file: %s",r.c_str());
  return {};
 }
 std::string c=root+"/"+r;return IsFile(c)?c:std::string();
}
std::string ReplacementAt(int fd,const char* p){
 if(!p)return {};if(p[0]=='/')return Replacement(p);if(fd==AT_FDCWD)return Replacement(p);
 char link[64],base[PATH_MAX+1];snprintf(link,sizeof(link),"/proc/self/fd/%d",fd);
 ssize_t n=readlink(link,base,PATH_MAX);if(n<=0||n>=PATH_MAX)return {};base[n]=0;
 std::string full(base);if(full.back()!='/')full+='/';full+=p;return Replacement(full.c_str());
}
void Scan(const std::string& path){
 DIR* d=opendir(path.c_str());if(!d){Log("[SCAN_ERROR] %s errno=%d",path.c_str(),errno);return;}
 dirent* e;while((e=readdir(d))){if(!strcmp(e->d_name,".")||!strcmp(e->d_name,".."))continue;
  std::string f=path+"/"+e->d_name;struct stat s{};if(lstat(f.c_str(),&s)||S_ISLNK(s.st_mode))continue;
  if(S_ISDIR(s.st_mode))Scan(f);else if(S_ISREG(s.st_mode))
   Log("[FOUND] %s (%lld bytes)",f.substr(root.size()+1).c_str(),(long long)s.st_size);
 }closedir(d);
}
bool ReadOnly(int f){return (f&O_ACCMODE)==O_RDONLY&&!(f&O_CREAT);}
bool HasMode(int f){
 if(f&O_CREAT)return true;
#ifdef O_TMPFILE
 if((f&O_TMPFILE)==O_TMPFILE)return true;
#endif
 return false;
}
int CallOpen(const char* p,int f,mode_t m,bool hm){return hm?realOpen(p,f,m):realOpen(p,f);}
int CallOpenAt(int d,const char* p,int f,mode_t m,bool hm){return hm?realOpenAt(d,p,f,m):realOpenAt(d,p,f);}
FILE* HookFopen(const char* p,const char* m){
 if(!realFopen)return nullptr;Guard g;if(!g.owns||!p||!m)return realFopen(p,m);
 bool ro=strchr(m,'r')&&!strchr(m,'w')&&!strchr(m,'a')&&!strchr(m,'+');
 if(ro){std::string r=Replacement(p);if(!r.empty()){FILE* f=realFopen(r.c_str(),m);if(f){Log("[REDIRECT][fopen] %s => %s",p,r.c_str());return f;}Log("[REDIRECT_FAILED][fopen] %s => %s",p,r.c_str());}}
 return realFopen(p,m);
}
int HookOpen(const char* p,int f,...){
 if(!realOpen)return -1;bool hm=HasMode(f);mode_t m=0;if(hm){va_list a;va_start(a,f);m=va_arg(a,mode_t);va_end(a);}
 Guard g;if(!g.owns||!p)return CallOpen(p,f,m,hm);
 if(ReadOnly(f)){std::string r=Replacement(p);if(!r.empty()){int fd=CallOpen(r.c_str(),f,m,hm);if(fd>=0){Log("[REDIRECT][open] %s => %s",p,r.c_str());return fd;}Log("[REDIRECT_FAILED][open] %s => %s",p,r.c_str());}}
 return CallOpen(p,f,m,hm);
}
int HookOpenAt(int d,const char* p,int f,...){
 if(!realOpenAt)return -1;bool hm=HasMode(f);mode_t m=0;if(hm){va_list a;va_start(a,f);m=va_arg(a,mode_t);va_end(a);}
 Guard g;if(!g.owns||!p)return CallOpenAt(d,p,f,m,hm);
 if(ReadOnly(f)){std::string r=ReplacementAt(d,p);if(!r.empty()){int fd=CallOpenAt(AT_FDCWD,r.c_str(),f,m,hm);if(fd>=0){Log("[REDIRECT][openat] %s => %s",p,r.c_str());return fd;}Log("[REDIRECT_FAILED][openat] %s => %s",p,r.c_str());}}
 return CallOpenAt(d,p,f,m,hm);
}
bool InstallHooks(){
 void* f=dlsym(RTLD_DEFAULT,"fopen");void* o=dlsym(RTLD_DEFAULT,"open");void* oa=dlsym(RTLD_DEFAULT,"openat");
 if(!f||!o||!oa){Log("[HOOK_ERROR] unresolved libc symbols fopen=%p open=%p openat=%p",f,o,oa);return false;}
 bool a=aml->HookPLT(gameHandle,f,reinterpret_cast<void**>(&realFopen));
 bool b=aml->HookPLT(gameHandle,o,reinterpret_cast<void**>(&realOpen));
 bool c=aml->HookPLT(gameHandle,oa,reinterpret_cast<void**>(&realOpenAt));
 Log("[HOOK_PLT] libGTASA fopen=%d open=%d openat=%d",a,b,c);return a&&b&&c;
}

constexpr size_t kShaderCapacity = 32 * 1024;
char gradingShaderOwn[kShaderCapacity + 1]{};
char contrastShaderOwn[kShaderCapacity + 1]{};

bool LoadShaderOverride(const char* symbolName, const char* relativePath,
                        char* storage, size_t capacity) {
    uintptr_t symbol = aml->GetSym(gameHandle, symbolName);
    if (!symbol) {
        Log("[SHADER_SKIP] symbol unavailable: %s", symbolName);
        return false;
    }

    const std::string fullPath = root + "/" + relativePath;
    FILE* file = fopen(fullPath.c_str(), "rb");
    if (!file) {
        Log("[SHADER_SKIP] file not found: %s", fullPath.c_str());
        return false;
    }

    const size_t bytes = fread(storage, 1, capacity, file);
    const bool oversized = !feof(file);
    fclose(file);
    if (oversized || bytes == 0) {
        storage[0] = 0;
        Log("[SHADER_SKIP] invalid shader size: %s (%zu bytes)", relativePath, bytes);
        return false;
    }
    storage[bytes] = 0;

    if (!strstr(storage, "void main") || !strstr(storage, "Diffuse")) {
        storage[0] = 0;
        Log("[SHADER_SKIP] shader failed basic source validation: %s", relativePath);
        return false;
    }

    const char** shaderSlot = reinterpret_cast<const char**>(symbol);
    if (!shaderSlot || !*shaderSlot) {
        Log("[SHADER_SKIP] original shader slot is null: %s", symbolName);
        storage[0] = 0;
        return false;
    }

    *shaderSlot = storage;
    Log("[SHADER_OVERRIDE] %s <= %s (%zu bytes)", symbolName, relativePath, bytes);
    return true;
}

void InstallShaderOverrides() {
    // These are exported shader-source pointer variables used by GTA SA's
    // built-in post-processing path. No guessed code offsets or binary patches.
    LoadShaderOverride("gradingPShader", "shaders/fragment/grading.glsl",
                       gradingShaderOwn, kShaderCapacity);
    LoadShaderOverride("contrastPShader", "shaders/fragment/contrast.glsl",
                       contrastShaderOwn, kShaderCapacity);
}

bool Initialize(){
 const char* p=aml->GetAndroidDataPath();if(!p||!*p)return false;
 root=std::string(p)+"/MiModGrafico";if(!Mkdirs(root))return false;
 for(auto d:dirs)if(!Mkdirs(root+"/"+d))return false;
 logFd=open((root+"/logs/MiModGrafico.log").c_str(),O_WRONLY|O_CREAT|O_APPEND|O_CLOEXEC,0664);
 if(logFd<0)return false;Log("MiModGrafico file redirector starting; root=%s",root.c_str());
 uintptr_t base=aml->GetLib("libGTASA.so");if(!base){Log("[ERROR] libGTASA.so not loaded");return false;}
 gameHandle=aml->GetLibHandle(base);if(!gameHandle){Log("[ERROR] libGTASA handle unavailable");return false;}
 InstallShaderOverrides();
 Log("[SCAN] begin");Scan(root);Log("[SCAN] complete");
 if(!InstallHooks()){Log("[ERROR] PLT hook installation failed");return false;}
 Log("[READY] redirector active");return true;
}
}
ON_MOD_LOAD(){if(!Initialize())Log("[FATAL] initialization failed");}
