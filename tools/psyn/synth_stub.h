#pragma once
// Twisted (CE-009): what the real Synth.cpp, FileSystemAdapter.cpp and PsynEngine.cpp need of the firmware (synth_check.cpp)
#include "Platform.h"
#include "config.h"
#include <cassert>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#define __NOINIT(x)
constexpr uint32_t SAMPLE_MEMORY_SIZE = 4 * 1024 * 1024, SHARED_SCRATCH_MEMORY_SIZE = 768 * 1024, EDIT_BUFF_SIZE = 256 * 1024,
                   EDIT_BUFF_OFFSET = SAMPLE_MEMORY_SIZE - 4 * EDIT_BUFF_SIZE;
constexpr int kSampleInstrumentsCount = 4;
static constexpr int kSynthMacrosCount = 6, kCCMinValue = 0, kCCMidValue = 63, kCCMaxValue = 127;
struct SynthPartSettings { float gainDb; int32_t voiceCount; int32_t synthType; float panning; char patchName[32]; float reverbSend, delaySend; uint8_t macroValue[kSynthMacrosCount]; };
struct strMtValues { SynthPartSettings synthPart[4]; };
struct strSampleMemory { int16_t* address[2]; uint32_t ramFrames; bool isStreamed; };
struct Project
{
    uint32_t used_memory, max_memory;
    struct { uint8_t isActive; struct { uint32_t length; } sample; } instrument[kSampleInstrumentsCount];
    strSampleMemory sampleMemory[kSampleInstrumentsCount];
    strMtValues values;
};
extern Project mtProject;
struct AudioHold {};
struct mtEffect { void clearLoadedData() {} };
extern mtEffect* sampleEditorEffect[2];
#define DISABLE_AUDIO_INTERRUPTS() ((void)0)
#define ENABLE_AUDIO_INTERRUPTS() ((void)0)
// the card: a map. '/' or '\' between folders, as FatFs
struct Card : FileSystem
{
    struct H { std::string name; size_t at; };
    std::map<std::string, std::vector<uint8_t>> files;
    std::map<std::string, bool> folders;
    static std::string c(const char* p) { std::string s(p); for (auto& x : s) if (x == '\\') x = '/'; while (!s.empty() && s[0] == '/') s = s.substr(1); while (!s.empty() && s.back() == '/') s.pop_back(); return s; }
    bool exists(const char* p) override { const auto s = c(p); if (files.count(s) || folders.count(s)) return true; for (auto& f : files) if (f.first.rfind(s + "/", 0) == 0) return true; return false; }
    bool rename(const char* a, const char* b) override { if (exists(b) || !files.count(c(a))) return false; files[c(b)] = files[c(a)]; files.erase(c(a)); return true; }
    bool mkdir(uint8_t, const char* p, bool) override { folders[c(p)] = true; return true; }
    bool remove(const char* p) override { return files.erase(c(p)) != 0; }
    size_t getFileSize(const char* p) override { return files.count(c(p)) ? files[c(p)].size() : 0; }
    size_t getFileSize(FileHandle h) override { return files[((H*)h)->name].size(); }
    std::tuple<bool, FileHandle> openFile(const char* p, FileOpenMode m, FileHandle*) override { const auto s = c(p); if (m == kRead && !files.count(s)) return { false, nullptr }; if (m == kWriteCreateNew) files[s].clear(); return { true, new H{ s, 0 } }; }
    int32_t readFile(void* to, size_t n, FileHandle h) override { auto* x = (H*)h; auto& v = files[x->name]; n = std::min(n, v.size() - x->at); memcpy(to, v.data() + x->at, n); x->at += n; return n; }
    int32_t writeFile(const void* from, size_t n, FileHandle h) override { auto* x = (H*)h; auto& v = files[x->name]; if (v.size() < x->at + n) v.resize(x->at + n); memcpy(v.data() + x->at, from, n); x->at += n; return n; }
    bool seekFile(uint32_t pos, FileHandle h) override { ((H*)h)->at = pos; return true; }
    bool seekFileCur(int by, FileHandle h) override { ((H*)h)->at += (int32_t)by; return true; }
    void closeFile(FileHandle h, bool) override { delete (H*)h; }
    bool isSdCardInserted() override { return true; }
    void listDirContents(const char* dir, DirContentType, std::function<bool(const char*)> filter, char* names, int, int, int& count, char** list) override
    { const auto d = c(dir) + "/"; int n = 0; for (auto& f : files) if (f.first.rfind(d, 0) == 0) { const auto s = f.first.substr(d.size()); if (s.find('/') != std::string::npos || (filter && !filter(s.c_str())) || n >= count) continue; list[n++] = names; strcpy(names, s.c_str()); names += s.size() + 1; } count = n; }
#include "card_rest.h" // the calls that this test never makes
};
struct Files { FileSystem* fs; FileSystem* getFileSystem() { return fs; } void createPatchesFolder() {} };
extern Files newFileManager;
struct cFileTransfer { static bool copyFile(FileSystem* fs, const char* a, const char* b) { auto* card = (Card*)fs; if (!card->files.count(Card::c(a))) return false; card->files[Card::c(b)] = card->files[Card::c(a)]; return true; } };
extern "C" uint32_t tw_timer_now(void);
#define TW_PSYN_UNPROTECTED_TEST
#define TW_PSYN_CYCLES (tw_timer_now() * 29u)
