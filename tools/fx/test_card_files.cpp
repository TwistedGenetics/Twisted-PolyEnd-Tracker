// Twisted: see test_card_files.py
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <strings.h>
#include <utility>
#include <vector>

using Bytes = std::vector<uint8_t>;
static std::map<std::string, Bytes> card;
static int callsLeft = -1; // the card fails from this call on; -1: never
static int openFiles = 0;
static std::string clean(const char* p) { while (*p == '/') p++; return p; }
static bool works() { return callsLeft < 0 || callsLeft-- > 0 || (callsLeft = 0, false); }

struct FileSystem
{
    enum class FileOpenMode { kRead, kWriteCreateNew };
    struct FileHandle { std::string name; size_t* pos; };
    std::pair<bool, FileHandle> openFile(const char* p, FileOpenMode m)
    {
        const std::string n = clean(p);
        if (!works() || (m == FileOpenMode::kRead && !card.count(n)) || (m != FileOpenMode::kRead && card.count(n)))
            return { false, {} };
        if (m != FileOpenMode::kRead)
            card[n] = {};
        openFiles++;
        return { true, { n, new size_t(0) } };
    }
    void closeFile(FileHandle& h) { openFiles--; delete h.pos; h.pos = nullptr; }
    int32_t readFile(void* to, int32_t n, FileHandle& h)
    {
        if (!works())
            return -1;
        const Bytes& f = card[h.name];
        n = (int32_t)std::min<size_t>(n, f.size() - std::min(f.size(), *h.pos));
        if (n > 0)
            memcpy(to, f.data() + *h.pos, n);
        *h.pos += n;
        return n;
    }
    int32_t writeFile(void* from, int32_t n, FileHandle& h)
    {
        if (!works())
            n /= 2; // a full card takes a part
        Bytes& f = card[h.name];
        f.insert(f.end(), (uint8_t*)from, (uint8_t*)from + n);
        *h.pos += n;
        return n;
    }
    bool seekFile(int to, FileHandle& h) { *h.pos = to; return works(); }
    bool seekFileCur(int by, FileHandle& h) { *h.pos += by; return works() && *h.pos <= card[h.name].size(); }
    bool exists(const char* p) { return card.count(clean(p)); }
    // deleting and renaming do not count: they are the last steps, and the test looks at what comes before them
    bool remove(const char* p) { return card.erase(clean(p)); }
    bool rename(const char* a, const char* b)
    {
        if (!card.count(clean(a)) || card.count(clean(b)))
            return false;
        card[clean(b)] = card[clean(a)];
        return card.erase(clean(a));
    }
} theCard;
static FileSystem* getFileSystem() { return &theCard; }

constexpr int kMaxFilePathLen = 255;
constexpr uint32_t kPtfxSecondarySampleOffset = 512 * 1024, kPtfxSecondarySampleBytes = 232 * 1024;
static uint8_t* externalRamScratchBuff = new uint8_t[kPtfxSecondarySampleOffset + kPtfxSecondarySampleBytes]; // ends where its part ends
static uint32_t s_secondarySampleFrames;
static uint8_t s_secondarySampleChannels;
static char s_selectedFilePaths[12][kMaxFilePathLen + 1];
static bool s_pathsCleared;
struct PtfxLoader
{
    static bool loadSecondaryWavFile(const char*);
    static const int16_t* getSecondarySample(uint32_t*, uint8_t*);
    static void setSelectedFilePath(uint8_t, const char*);
    static const char* getSelectedFilePath(uint8_t);
    static void clearSelectedFiles();
};
struct PtfxEntry { char filename[42]; };

struct Params { uint8_t paramsNumber; const char* displayType; };
struct Editor { Params p{ 5, "wftsd" }; const Params& getCurrentEffectDisplayParams() const { return p; } } theEditor, *SE = &theEditor;

constexpr int kSampleInstrumentsCount = 48, READ_WRITE_BUFOR_SIZE = 32640;
static uint8_t* externalRamFileManagerBuffL = new uint8_t[READ_WRITE_BUFOR_SIZE];
struct strInstrument { uint8_t isActive; struct { char file_name[32]; uint32_t length; } sample; int volume; };
struct strInstrumentFile { char name[32]; uint32_t length; int volume; };
struct strSampleMemory { int16_t* address[2]; bool isStreamed; uint32_t fileDataOffset; bool stereo; };
static struct { strInstrument instrument[48]; strSampleMemory sampleMemory[48]; } mtProject;
static struct { std::string path; const char* getInstrumentStreamPath(int) { return path.c_str(); } } voiceStreamManager;
static bool hasFileExtension(const char* n, const char* e) { const char* d = strrchr(n, '.'); return d && !strcasecmp(d + 1, e); }
struct cFileManager
{
    FileSystem* fileSystem = &theCard;
    FileSystem* getFileSystem() { return fileSystem; }
    bool saveInstrumentToPtiFile(uint8_t, const char*);
    bool isInstrumentStereo(int i) { return mtProject.sampleMemory[i].stereo; }
    void writeInstrumentToFileStruct(strInstrument* i, strInstrumentFile* f, int)
    {
        memcpy(f->name, i->sample.file_name, 32);
        f->length = i->sample.length;
        f->volume = i->volume;
    }
} newFileManager;

namespace MoreSlices { constexpr char kHasMore = 77; static bool exportBegins(int, const char*) { return true; } static void exported(int, const char*) {} } // TG-013: test_more_slices.py

#include "firmware_parts.inc"

static int failed = 0;
static void check(bool ok, const char* what) { failed += !ok; printf("%s  %s\n", ok ? "ok  " : "FAIL", what); }

static Bytes wav(int format, int channels, int bits, const Bytes& data, bool extensible = false, uint32_t dataSize = 0)
{
    Bytes b;
    auto text = [&](const char* s) { b.insert(b.end(), s, s + 4); };
    auto num = [&](uint32_t v, int n) { while (n--) { b.push_back(v & 255); v >>= 8; } };
    text("RIFF"); num(0, 4); text("WAVE");
    text("LIST"); num(3, 4); num(0, 4); // an odd chunk first
    text("fmt "); num(extensible ? 40 : 16, 4); num(extensible ? 0xFFFE : format, 2); num(channels, 2); num(44100, 4);
    num(44100 * channels * bits / 8, 4); num(channels * bits / 8, 2); num(bits, 2);
    if (extensible) { num(22, 2); num(bits, 2); num(3, 4); num(format, 2); for (int i = 0; i < 14; i++) num(0, 1); }
    text("data"); num(dataSize ? dataSize : data.size(), 4); b.insert(b.end(), data.begin(), data.end());
    return b;
}

int main()
{
    // --- the second sample (CE-043)
    const int16_t want[] = { 0, 256, -256, 32512, -32768, 5120 };
    auto same = [&](int channels) {
        uint32_t frames; uint8_t ch;
        const int16_t* s = PtfxLoader::getSecondarySample(&frames, &ch);
        return s && ch == channels && frames == 6u / channels && !memcmp(s, want, sizeof(want));
    };
    for (int bits : { 8, 16, 24, 32 })
        for (int channels : { 1, 2 })
            for (bool ext : { false, true })
            {
                Bytes d;
                for (int v : want)
                {
                    const uint32_t u = bits == 8 ? (uint32_t)((v >> 8) + 128) : (uint32_t)v << (bits - 16);
                    for (int k = 0; k < bits / 8; k++) d.push_back(u >> (8 * k));
                }
                card["a.wav"] = wav(1, channels, bits, d, ext);
                char what[80];
                snprintf(what, sizeof(what), "WAV %d bit, %d channel(s)%s: every value right", bits, channels, ext ? ", extensible" : "");
                check(PtfxLoader::loadSecondaryWavFile("/a.wav") && same(channels), what);
            }
    {
        const float f[] = { 0.f, 1.f, -1.f, 9.f, -9.f, NAN };
        card["a.wav"] = wav(3, 1, 32, Bytes((uint8_t*)f, (uint8_t*)f + 20));
        uint32_t n;
        const bool ok = PtfxLoader::loadSecondaryWavFile("a.wav");
        const int16_t* s = PtfxLoader::getSecondarySample(&n, nullptr);
        check(ok && n == 5 && s[1] == 32767 && s[2] == -32767 && s[3] == 32767 && s[4] == -32767, "WAV float: limited to full scale");
    }
    card["long.wav"] = wav(1, 2, 16, Bytes(400000, 1));
    uint32_t frames;
    check(PtfxLoader::loadSecondaryWavFile("long.wav") && PtfxLoader::getSecondarySample(&frames, nullptr) && frames == 232 * 1024 / 4,
          "WAV longer than its memory: cut, nothing written past the end");
    card["short.wav"] = wav(1, 2, 16, Bytes(101, 1), false, 4000);
    check(PtfxLoader::loadSecondaryWavFile("short.wav") && PtfxLoader::getSecondarySample(&frames, nullptr) && frames == 25, "WAV shorter than it says: what is there");
    card["text.wav"] = Bytes(500, 'x');
    check(!PtfxLoader::loadSecondaryWavFile("text.wav") && !PtfxLoader::getSecondarySample(&frames, nullptr) && !frames, "no WAV: refused, and the old one is gone");
    {
        const Bytes good = wav(1, 2, 24, Bytes(600, 3), true);
        uint32_t seed = 1;
        for (int i = 0; i < 20000; i++) // damaged files; the sanitisers watch
        {
            Bytes b = good;
            for (int k = 0; k < 3; k++) { seed = seed * 1103515245 + 12345; b[(seed >> 8) % 90] = seed >> 20; }
            if (i & 1) b.resize((seed >> 4) % b.size());
            card["bad.wav"] = b;
            PtfxLoader::loadSecondaryWavFile("bad.wav");
        }
        for (int i = 0; i < 40; i++) { card["bad.wav"] = good; callsLeft = i; PtfxLoader::loadSecondaryWavFile("bad.wav"); }
        callsLeft = -1;
        check(openFiles == 0, "20,000 damaged files and a card failing at each call: no crash, every file closed");
    }

    // --- presets (CE-041)
    PtfxEntry plugin{ "cross_mod.ptfx" }, other{ "speech_gen.ptfx" };
    float values[12] = { 1, .5f, 1, 0, -3 };
    PtfxLoader::clearSelectedFiles();
    PtfxLoader::setSelectedFilePath(0, "/Samples/Break.wav");
    PtfxLoader::setSelectedFilePath(1, "not a file parameter");
    PtfxLoader::setSelectedFilePath(2, "HELLO");
    PtfxPresetFileHeader h{};
    check(!saveModularPreset("Effects/Presets/x.ptp", &plugin, values), "preset saved");
    const Bytes good = card["Effects/Presets/x.ptp"];
    PtfxLoader::clearSelectedFiles();
    check(!loadModularPreset("/Effects/Presets/x.ptp", &plugin, h) && !memcmp(h.params, values, sizeof(values)) && h.numParams == 5 &&
            !strcmp(PtfxLoader::getSelectedFilePath(0), "/Samples/Break.wav") && !strcmp(PtfxLoader::getSelectedFilePath(2), "HELLO") &&
            !*PtfxLoader::getSelectedFilePath(1) && !*PtfxLoader::getSelectedFilePath(3), "preset loaded: values, file and text back");
    check(good.size() == 100 + 2 + 18 + 2 + 5 && !memcmp(good.data(), "PTFP\1\0", 6), "preset file: CE 1.1.1's layout");
    auto kept = [] { return !strcmp(PtfxLoader::getSelectedFilePath(0), "/Samples/Break.wav") && !strcmp(PtfxLoader::getSelectedFilePath(2), "HELLO"); };
    check(loadModularPreset("Effects/Presets/x.ptp", &other, h) && kept(), "another plugin's preset: refused, nothing changes");
    bool all = true;
    for (size_t n = 0; n < good.size(); n++) { card["cut.ptp"] = Bytes(good.begin(), good.begin() + n); all &= loadModularPreset("cut.ptp", &plugin, h) && kept(); }
    check(all, "a preset cut at any place: refused, nothing changes");
    card["nan.ptp"] = good; memset(&card["nan.ptp"][60], 0xFF, 4);
    check(loadModularPreset("nan.ptp", &plugin, h) && kept(), "a value that is no number: refused");
    all = true;
    for (int i = 0; i < 6; i++)
    {
        callsLeft = i;
        const bool ok = !saveModularPreset("Effects/Presets/x.ptp", &plugin, values);
        callsLeft = -1;
        all &= card["Effects/Presets/x.ptp"] == good && (ok || !card.count("Effects/Presets/x.ptp.part"));
    }
    check(all && openFiles == 0, "a card failing at any write: the preset that was there stays");

    // --- a plugin's own files (CE-046)
    char buffer[1000];
    for (int i = 0; i < 1000; i++) buffer[i] = i;
    char back[1000] = {};
    check(hostWriteFile("/out.bin", buffer, 1000) == 1000 && hostReadFile("/out.bin", back, 1000) == 1000 && !memcmp(back, buffer, 1000) &&
            hostReadFile("out.bin", back, 300) == 300 && hostReadFile("none", back, 10) == -1, "plugin files: written and read");
    for (int i = 0; i < 5; i++) { callsLeft = i; hostWriteFile("out.bin", back, 1000); }
    callsLeft = -1;
    check(card["out.bin"].size() == 1000 && hostWriteFile("", buffer, 1) == -1 && openFiles == 0, "plugin files: a failing card costs nothing");

    // --- Save .pti (CE-050)
    static int16_t sound[2][40000];
    for (int i = 0; i < 40000; i++) { sound[0][i] = i * 7; sound[1][i] = i * 13 + 1; }
    auto& ins = mtProject.instrument[3];
    auto& mem = mtProject.sampleMemory[3];
    for (bool stereo : { false, true })
        for (bool streamed : { false, true })
        {
            ins = strInstrument{ 1, { "old name", 40000 }, 77 };
            mem = { { sound[0], sound[1] }, streamed, 500, stereo };
            Bytes data((uint8_t*)sound[0], (uint8_t*)sound[0] + 80000);
            if (stereo) data.insert(data.end(), (uint8_t*)sound[1], (uint8_t*)sound[1] + 80000);
            Bytes src(500, 9); src.insert(src.end(), data.begin(), data.end()); src.insert(src.end(), 50, 8);
            card["Workspace/s.pti"] = src; voiceStreamManager.path = "/Workspace/s.pti";
            card.erase("Instruments/Big Bass.pti");
            const bool ok = newFileManager.saveInstrumentToPtiFile(3, "/Instruments/Big Bass.pti");
            const Bytes f = card["Instruments/Big Bass.pti"];
            const strInstrumentFile* hd = (const strInstrumentFile*)f.data();
            bool right = ok && f.size() == sizeof(*hd) + data.size() && !strcmp(hd->name, "Big Bass") && hd->length == 40000 && hd->volume == 77 &&
                         !memcmp(f.data() + sizeof(*hd), data.data(), data.size()) && !strcmp(ins.sample.file_name, "old name");
            for (int i = 0; i < 12; i++)
            {
                callsLeft = i;
                const bool saved = newFileManager.saveInstrumentToPtiFile(3, "Instruments/Big Bass.pti");
                callsLeft = -1;
                right &= card["Instruments/Big Bass.pti"] == f && (saved || !card.count("Instruments/Big Bass.pti.part"));
            }
            char what[120];
            snprintf(what, sizeof(what), ".pti, %s, %s: all of the sound, and a failing card never costs the old file", stereo ? "stereo" : "mono", streamed ? "streamed" : "in memory");
            check(right && openFiles == 0, what);
            if (streamed) check(!newFileManager.saveInstrumentToPtiFile(3, "workspace/S.PTI") && card["Workspace/s.pti"] == src, ".pti: never over the file it plays from");
        }
    ins.isActive = 0;
    check(!newFileManager.saveInstrumentToPtiFile(3, "Instruments/x.pti") && !newFileManager.saveInstrumentToPtiFile(48, "a.pti") &&
            !newFileManager.saveInstrumentToPtiFile(3, "/"), ".pti: an empty slot or name is refused");
    printf("\ncard files: %d failed\n", failed);
    return failed != 0;
}
