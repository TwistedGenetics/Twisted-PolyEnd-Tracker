// Twisted (TG-157 to 163, 165, 178). Each start of the Tracker is a process of its own (nothing is left in memory); the cards are
// memory that all of them see. The final test of the specification: a project is collected on one card and restored on another
// that is clean or has other files in the same places; its synth parts must give the same samples, bit for bit.
#include "fat_card.h"
#include "ProjectJob.h"
#include "engines/ProjectSounds.h"
#include "AutoBackup.h"
#include "FileRecovery.h"
#include "fileManager.h"
#include "Tracker.h"
#include "engines/CraftySynthVoice.h"
#include "engines/CraftyTables.h"
#include "engines/CraftyBanks.h"
#include "engines/CraftyUser.h"
#include "engines/DxBanks.h"
#include "engines/FmSynthVoice.h"
#include "PolySynth/MidiEvent.h"
#include "PolySynth/Patch.h"
#include "PolySynth/sdk/InstrumentVoice.h"
extern "C" {
#include "crafty/cr_patch.h"
#include "crafty/cr_user.h"
#include "crafty/cr_inst.h"
}
#include <array>
#include <cmath>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
unsigned testMs = 0; FileSystem* testCard = nullptr; Manager newFileManager;
extern "C" void twCrashCrumb(uint32_t) {}
namespace twisted_dx { int factory(); }
using namespace polysynth;
using Bytes = std::vector<uint8_t>;
using Op = ProjectJob::Op; using State = ProjectJob::State;
constexpr uint32_t kSectors = 80 * 2048;
struct Shared { long sectors; uint64_t sound[3]; char first[80], second[80], report[256]; long steps; int state; bool asked; char ask1[80], ask2[80]; };
static Shared* out; static int failures = 0, checks = 0;
#define CHECK(ok, ...) do { checks++; if (!(ok)) { failures++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

// ------------------------------------------------------------------------------------------------ cards and starts
struct Card { uint8_t* bytes; uint32_t sectors; int kind; };
template<class T> T* shared(size_t n) { return (T*)mmap(nullptr, n, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0); }
static FatCard* fs; static Image image;
static Card* newCard(int kind, uint32_t sectors = kSectors)
{
    Card* c = new Card{ shared<uint8_t>(sectors * 512ull), sectors, kind }; Image i; FatCard::format(i, sectors, kind, kind == FM_FAT32 ? 512 : 4096); memcpy(c->bytes, i.bytes.data(), i.bytes.size()); inserted = nullptr; return c;
}
static void freeCard(Card* c) { munmap(c->bytes, c->sectors * 512ull); delete c; }
static Card* copyOf(const Card* from) { Card* c = new Card{ shared<uint8_t>(from->sectors * 512ull), from->sectors, from->kind }; memcpy(c->bytes, from->bytes, from->sectors * 512ull); return c; }
static void idle(int n = 1) { while (n-- > 0) { testMs += 5; twistedCraftyBuildTables(); twistedCraftyService(); twistedDxService(); } }
// One start of the Tracker with this card. power: sectors until it goes
static void start(Card* c, const std::function<void()>& what, long power = -1)
{
    fflush(stdout); const pid_t p = fork();
    if (p == 0)
    {
        failures = checks = 0; image.sectors = c->sectors; image.bytes.assign(c->bytes, c->bytes + c->sectors * 512ull); fs = new FatCard; fs->insert(image); testCard = fs;
        testMs = 30000; sectorsWritten = 0; powerFor = power; FileRecovery::recover(fs); createCraftySynth(); createFmSynth(); what();
        out->sectors = sectorsWritten; memcpy(c->bytes, image.bytes.data(), image.bytes.size()); fflush(stdout); _exit(failures > 100 ? 100 : failures);
    }
    int s = 0; waitpid(p, &s, 0); checks++; if (!WIFEXITED(s)) { failures++; printf("FAIL crashed (%d)\n", s); } else failures += WEXITSTATUS(s);
}
static void waitAt(int at) { for (int i = 0; i < 12000 && powerFor != 0 && !project_engines::settled(); i++) idle(); if (powerFor == 0) return; CHECK(project_engines::settled(), "the lists were not read: ready %d places %d tables %d", project_engines::ready(), project_engines::placesSettled(), twisted_tables::scanning()); if (!project_engines::settled()) printf("  from line %d\n", at); }
#define wait() waitAt(__LINE__)
static bool put(const std::string& path, const Bytes& b)
{
    for (size_t k = 1; (k = path.find('/', k)) != std::string::npos; k++) f_mkdir(path.substr(0, k).c_str());
    FIL f; UINT n = 0; if (f_open(&f, path.c_str(), FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return false; const bool ok = f_write(&f, b.data(), b.size(), &n) == FR_OK && n == b.size(); return f_close(&f) == FR_OK && ok;
}
static Tree tree(const char* dir) { Tree t; readTree(dir, t); return t; }
static std::vector<std::string> told;
static void tellPath(const char* dir, const char* final) { told.push_back(std::string(dir) + ">" + final); // as updateProjectFileMetadata() does
    FIL f; UINT n; if (f_open(&f, (std::string(dir) + "/project.mt").c_str(), FA_READ | FA_WRITE) != FR_OK) return; if (f_size(&f) != 2324) { f_close(&f); return; } char t[100] = {}; snprintf(t, sizeof t, "%s", final); f_lseek(&f, 2100); f_write(&f, t, sizeof t, &n); f_close(&f);
}
static std::string pathIn(const char* project) { FIL f; UINT n; char t[100] = {}; if (f_open(&f, (std::string(project) + "/project.mt").c_str(), FA_READ) != FR_OK) return ""; f_lseek(&f, 2100); f_read(&f, t, sizeof t, &n); f_close(&f); return t; }
static uint8_t* const io = (uint8_t*)aligned_alloc(32, ProjectJob::kIoBytes);
static State run(Op op, const char* path, bool go = true, int stopAfter = -1)
{
    auto* j = new ProjectJob; const ProjectJob::Host h{ tellPath, "1.25.0" }; j->start(op, fs, path, io, h); out->asked = false; long n = 0;
    while (n < 400000 && (j->getState() == State::kRunning || j->getState() == State::kAsk))
    {
        if (j->getState() == State::kAsk) { out->asked = true; strcpy(out->ask1, j->line1()); strcpy(out->ask2, j->line2()); if (!go) { j->cancel(); break; } j->go(); }
        if (n == stopAfter) { j->cancel(); break; }
        j->step(); idle(); n++; CHECK(j->getPercent() >= 0 && j->getPercent() < 100, "percent");
    }
    const State s = j->getState(); strcpy(out->first, j->line1()); strcpy(out->second, j->line2()); strcpy(out->report, j->reportPath()); out->steps = n; out->state = (int)s;
    CHECK(fs->openFiles == 0, "%d files are still open", fs->openFiles); CHECK(n < 400000, "it never ends"); delete j; return s;
}

// ------------------------------------------------------------------------------------------------ content
static uint32_t seed = 1; static uint32_t rnd() { return seed = seed * 1664525u + 1013904223u; }
static Bytes noise(size_t n, uint32_t s) { seed = s; Bytes b(n); for (auto& x : b) x = rnd() >> 24; return b; }
static void u32(Bytes& b, size_t at, uint32_t v) { memcpy(&b[at], &v, 4); }
static Bytes wave(int harmonic, int frames = 4)
{
    const uint32_t n = 2048 * frames * 2; Bytes b(44 + n); memcpy(&b[0], "RIFF", 4); u32(b, 4, 36 + n); memcpy(&b[8], "WAVEfmt ", 8); u32(b, 16, 16); b[20] = 1; b[22] = 1; u32(b, 24, 44100); u32(b, 28, 88200); b[32] = 2; b[34] = 16; memcpy(&b[36], "data", 4); u32(b, 40, n);
    for (int i = 0; i < 2048 * frames; i++) { const double t = 2 * M_PI * i / 2048; const int16_t v = int16_t(12000 * sin(t * harmonic) + 6000 * sin(t * (harmonic + 3) + i / 4096)); memcpy(&b[44 + i * 2], &v, 2); } return b;
}
static Bytes dxBank(int which) // 32 voices, every one different, all of them sound
{
    Bytes b(4104); const uint8_t head[6] = { 0xF0, 0x43, 0, 9, 0x20, 0 }; memcpy(&b[0], head, 6);
    for (int v = 0; v < 32; v++) { uint8_t* p = &b[6 + v * 128]; for (int o = 0; o < 6; o++) { uint8_t* q = p + o * 17; q[0] = 99; q[1] = 80; q[2] = 70; q[3] = 50; q[4] = 99; q[5] = 90; q[6] = 80; q[14] = 90 - o * 4 - which; q[15] = ((v + o) % 8) << 1; q[12] = 7 << 3; } p[102] = p[103] = p[104] = p[105] = 99; p[106] = p[107] = p[108] = p[109] = 50; p[110] = (v + which) % 32; p[111] = 6; p[117] = 24; char n[11]; snprintf(n, 11, "BNK%d V%02d  ", which, v); memcpy(p + 118, n, 10); }
    uint8_t s = 0; for (int i = 0; i < 4096; i++) s += b[6 + i]; b[4102] = (128 - (s & 127)) & 127; b[4103] = 0xF7; return b;
}
static Bytes userFile(int bank, int preset, int n)
{
    Bytes b(CR_USER_BYTES, 0xFF); cr_ubank_t u; memset(&u, 0, sizeof u); u.magic = CR_UBANK_MAGIC; ((uint8_t*)&u)[1] = 1; snprintf(u.name, sizeof u.name, "BANK%d", n);
    seed = 77 + n; for (size_t i = 0; i < sizeof u.w; i++) ((uint8_t*)&u.w)[i] = uint8_t(int(60 * sin(i * (n + 1) * 0.0245)) ); memcpy(&b[CR_FL_BANKS + bank * CR_SECTOR], &u, sizeof u);
    cr_patch_t p; (void)cr_preset_get(nullptr, 5 + n, &p); snprintf(p.name, sizeof p.name, "MINE%d", n); memcpy(&b[CR_FL_PRESETS + preset * CR_PATCH_BYTES], &p, sizeof p); return b;
}
using Set = std::vector<std::pair<int, float>>;
static Bytes patch(int type, int count, const Set& set)
{
    Bytes b{ 0x08, (uint8_t)type }; for (int i = 0; i < count; i++) { const float* v = nullptr; for (auto& s : set) if (s.first == i) v = &s.second; if (!v) { b.push_back(0x32); b.push_back(0); continue; } b.push_back(0x32); b.push_back(5); b.push_back(0x0D); b.insert(b.end(), (const uint8_t*)v, (const uint8_t*)v + 4); } return b;
}
static Bytes instrument(uint32_t frames, bool stream, uint32_t s) { Bytes a = noise(frames * 2, s), b(392); b[0] = 'T'; b[1] = 'I'; b[2] = 1; b[4] = 1; b[8] = b[9] = b[10] = b[11] = 9; b[12] = 372 & 255; b[13] = 372 >> 8; b[16] = 1; strcpy((char*)&b[21], "Break"); u32(b, 60, frames); if (stream) memcpy(&b[72], "BrkS", 4); b.insert(b.end(), a.begin(), a.end()); return b; }
static Bytes projectFile(int version = 17) { Bytes b(2324); b[0] = 'M'; b[1] = 'T'; b[4] = 1; b[5] = 25; b[8] = b[9] = b[10] = b[11] = version; b[12] = 2324 & 255; b[13] = 2324 >> 8; return b; }
static Bytes moreSlices(int instrument) { Bytes b(12 + 40); memcpy(&b[0], "TWSL", 4); b[4] = 1; b[5] = 1; b[6] = 16; b[12] = uint8_t(instrument); b[13] = 64; for (int i = 0; i < 32; i++) b[20 + i] = uint8_t(i * 7); uint32_t h = 2166136261u; for (int i = 12; i < 52; i++) h = (h ^ b[i]) * 16777619u; u32(b, 8, h); return b; }
static uint16_t moreCheck(const Bytes& b) { uint32_t h = 2166136261u ^ b[13]; for (int i = 0; i < 2 * (b[13] - 48); i++) h = (h ^ b[20 + i]) * 16777619u; return uint16_t(h ^ h >> 16); } // as MoreSlices::checkOf()
static void basics(const std::string& p)
{
    put(p + "/project.mt", projectFile()); Bytes pat = noise(8232, 5); memcpy(&pat[0], "KS", 2); pat[8] = pat[9] = pat[10] = pat[11] = 6; pat[12] = 8232 & 255; pat[13] = 8232 >> 8;
    put(p + "/patterns/pattern_01.mtp", pat); pat[100]++; put(p + "/patterns/pattern_12.mtp", pat); put(p + "/patterns/patternsMetadata", noise(700, 6)); put(p + "/patterns/frozen_3", noise(16452, 11)); put(p + "/patterns/twistedMixer", noise(1024, 12)); put(p + "/twistedSong", noise(900, 7)); put(p + "/breakLab", noise(1200, 8));
    put(p + "/instruments/1 Kick.pti", instrument(3000, false, 9)); { Bytes x = instrument(70000, true, 10); const uint16_t check = moreCheck(moreSlices(1)); x[72] = uint8_t(check); x[73] = uint8_t(check >> 8); x[74] = 'M'; put(p + "/instruments/02 Long Break.pti", x); put(p + "/patterns/twistedSlices", moreSlices(1)); } // more than 48 slices (TG-013) put(p + "/instruments/._1 Kick.pti", noise(50, 1));
}
constexpr int kCrafty = (int)InstrumentTypeId::kCraftySynth, kDx = (int)InstrumentTypeId::kFmSynth, kAcd = (int)InstrumentTypeId::kSimpleAnalogSynth;
constexpr int kTable1 = CR_NP + 1, kTable2 = CR_NP + 2;
static int bankValue(int param, int place) { project_engines::Ref r; r.kind = project_engines::Kind::kBank; r.param = param; return (int)project_engines::paramValue(r, place); }

// ------------------------------------------------------------------------------------------------ sound
static uint64_t sound(const std::string& file)
{
    FIL f; if (f_open(&f, file.c_str(), FA_READ) != FR_OK) return 1; Bytes b(f_size(&f)); UINT n; f_read(&f, b.data(), b.size(), &n); f_close(&f);
    auto type = b[1] == kCrafty ? createCraftySynth() : createFmSynth(); if (b[1] != kCrafty && b[1] != kDx) return 2;
    Patch::Metadata m{}; alignas(16) static unsigned char none[256]; type->createMetadata(*reinterpret_cast<Patch*>(none), m); auto v = type->createVoice(0);
    int id = 0; for (size_t i = 2; i < b.size(); id++) { if (b[i + 1] == 5) { float x; memcpy(&x, &b[i + 3], 4); v->onParamChange(id, x); } i += 2 + b[i + 1]; }
    InstrumentVoice::InstrumentVoiceContext ctx{ 120.0f }; std::array<sample_t, kAudioBufferSize> l{}, r{}; std::span<AudioBufferRef> aux{}; uint64_t h = 14695981039346656037ull; double energy = 0;
    const auto block = [&](bool count) { l.fill(0); r.fill(0); v->renderVoiceAudio(ctx, std::nullopt, AudioBufferStereoRef{ AudioBufferRef(l), AudioBufferRef(r) }, aux); if (!count) return; for (auto* a : { &l, &r }) for (float x : *a) { uint32_t u; memcpy(&u, &x, 4); h = (h ^ u) * 1099511628211ull; energy += x * x; } };
    for (int i = 0; i < 300; i++) { block(false); idle(2); } // the wavetable files come in
    v = type->createVoice(0); id = 0; for (size_t i = 2; i < b.size(); id++) { if (b[i + 1] == 5) { float x; memcpy(&x, &b[i + 3], 4); v->onParamChange(id, x); } i += 2 + b[i + 1]; }
    for (int i = 0; i < 300; i++) { block(false); idle(2); }
    MidiEvent e{}; e.type = MidiEvent::Type::kNoteOn; e.data.note.note = 45; e.data.note.velocity = 100; v->onMidiEvent(ctx, e); for (int i = 0; i < 200; i++) block(true);
    CHECK(energy > 1e-3, "%s is silent", file.c_str()); return h;
}
// A project is opened as the Tracker does it: its patches and its record of sounds in the workspace, then put()
struct Files : project_sounds::Parts
{
    std::string dir; explicit Files(std::string d) : dir(std::move(d)) {}
    std::string file(int p) const { return dir + "/" + char('0' + p) + ".patch"; }
    static Bytes get(const std::string& n) { FIL f; UINT k; if (f_open(&f, n.c_str(), FA_READ) != FR_OK) return {}; Bytes b(f_size(&f)); f_read(&f, b.data(), b.size(), &k); f_close(&f); return b; }
    bool read(int p, int& type, float* v, bool* set, int& count) override { const Bytes b = get(file(p)); if (b.size() < 2) return false; type = b[1]; count = 0; for (size_t i = 2; i < b.size(); count++) { set[count] = b[i + 1] == 5; v[count] = 0; if (set[count]) memcpy(&v[count], &b[i + 3], 4); i += 2 + b[i + 1]; } return true; }
    void write(int p, int param, float value) override { const Bytes b = get(file(p)); if (b.size() < 2) return; Bytes n(b.begin(), b.begin() + 2); int k = 0; for (size_t i = 2; i < b.size(); k++) { if (k == param) { n.insert(n.end(), { 0x32, 5, 0x0D }); n.insert(n.end(), (uint8_t*)&value, (uint8_t*)&value + 4); } else n.insert(n.end(), b.begin() + i, b.begin() + i + 2 + b[i + 1]); i += 2 + b[i + 1]; } put(file(p), n); }
};
static void* const workBytes = aligned_alloc(32, 32 * 1024);
constexpr char kRecord[] = "Workspace/patterns/twistedSounds";
static project_sounds::Result again() { wait(); project_sounds::forget(); project_engines::forgetKept(); Files parts("Workspace"); return project_sounds::put(fs, kRecord, parts, workBytes); } // the Tracker starts with this workspace
static project_sounds::Result openProject(const char* dir)
{
    wait(); f_mkdir("Workspace"); f_mkdir("Workspace/patterns"); project_sounds::copy(fs, (std::string(dir) + "/patterns/twistedSounds").c_str(), kRecord, true); for (const char* n : { "/0.patch", "/1.patch", "/2.patch" }) { const Bytes b = Files::get(std::string(dir) + n); f_unlink((std::string("Workspace") + n).c_str()); if (!b.empty()) put(std::string("Workspace") + n, b); }
    return again();
}
static void saveProject(const char* dir) // with what is in the workspace
{
    Files parts("Workspace"); CHECK(project_sounds::record(fs, kRecord, parts, workBytes), "record"); f_mkdir("Projects"); f_mkdir(dir); f_mkdir((std::string(dir) + "/patterns").c_str()); project_sounds::copy(fs, kRecord, (std::string(dir) + "/patterns/twistedSounds").c_str(), false); for (const char* n : { "/0.patch", "/1.patch", "/2.patch" }) { const Bytes b = Files::get(std::string("Workspace") + n); if (!b.empty()) put(std::string(dir) + n, b); }
}
static project_sounds::Result sounds(const char* dir) { const auto r = openProject(dir); for (int i = 0; i < 2; i++) out->sound[i] = sound(std::string("Workspace/") + char('0' + i) + ".patch"); return r; }

// ------------------------------------------------------------------------------------------------ the first card
constexpr char kJungle[] = "Projects/Jungle One";
static void fillSource(Card* c, bool broken = false)
{
    start(c, [&] {
        put("Crafty/Wavetables/Basses/Growl.wav", wave(2)); put("Crafty/Wavetables/Basses/Unused.wav", wave(5)); put("Crafty/Wavetables/Reese.wav", wave(3)); put("Crafty/Wavetables/Aaa.wav", wave(7));
        put("Crafty/Crafty Synth.user", userFile(6, 9, 1)); put("DX7/first.syx", dxBank(1)); put("DX7/second.syx", dxBank(2)); put("Samples/huge.wav", noise(100000, 3));
        wait(); basics(kJungle);
        const int growl = twisted_tables::idOf("Basses/Growl.wav"), reese = twisted_tables::idOf("Reese.wav"), bank = bankValue(CR_W2BANK + 1, 6); CHECK(growl > 0 && reese > 0 && bank > 0, "numbers %d %d %d", growl, reese, bank);
        put(std::string(kJungle) + "/0.patch", patch(kCrafty, CR_NP + 3, { { 0, float(CR_NFACTORY + 9) }, { kTable1, float(growl) }, { CR_W2BANK + 1, float(bank) } }));
        put(std::string(kJungle) + "/1.patch", patch(kDx, 12, { { 0, float(twisted_dx::factory() + 32 + 7) } }));
        put(std::string(kJungle) + "/2.patch", patch(kAcd, 20, { { 1, 0.5f } }));
        // others: only its folder, the file of the main folder twice, one that is gone
        basics("Projects/Sub/Plain"); put("Projects/Sub/Plain/2.patch", patch(kAcd, 20, {}));
        basics("Projects/Two Parts"); for (int i = 0; i < 2; i++) put("Projects/Two Parts/" + std::to_string(i) + ".patch", patch(kCrafty, CR_NP + 3, { { kTable1, float(reese) }, { kTable2, float(growl) } }));
        if (!broken) return;
        const int gone = twisted_tables::idOf("Basses/Unused.wav"); f_unlink("Crafty/Wavetables/Basses/Unused.wav");
        basics("Projects/Gone"); put("Projects/Gone/0.patch", patch(kCrafty, CR_NP + 3, { { kTable1, float(gone) } })); put("Projects/Gone/1.patch", patch(kDx, 12, { { 0, 900 } })); put("Projects/Gone/2.patch", patch(77, 4, { { 1, 1 } }));
        basics("Projects/Damaged"); put("Projects/Damaged/patterns/pattern_03.mtp", noise(500, 4)); Bytes cut = instrument(5000, false, 3); cut.resize(3000); put("Projects/Damaged/instruments/3 Cut.pti", cut); put("Projects/Damaged/instruments/4 Bad.pti", noise(600, 4)); put("Projects/Damaged/0.patch", noise(40, 9)); put("Projects/Damaged/project.mt", projectFile(19));
    });
}
static std::string readText(const char* p) { Tree t; FIL f; if (f_open(&f, p, FA_READ) != FR_OK) return ""; std::string s(f_size(&f), 0); UINT n; f_read(&f, s.data(), s.size(), &n); f_close(&f); return s; }
static void sameBut(const Tree& a, const Tree& b, const std::vector<std::string>& patches, const char* what) // b has all of a; only the patches may differ, in length not
{
    CHECK(a.size() == b.size(), "%s: %zu files, %zu before", what, b.size(), a.size());
    for (auto& [n, v] : a) { auto i = b.find(n); CHECK(i != b.end(), "%s: %s is gone", what, n.c_str()); if (i == b.end()) continue; bool may = false; for (auto& p : patches) may |= n == p; CHECK(may ? i->second.size() == v.size() : i->second == v, "%s: %s has changed", what, n.c_str()); }
}
static Tree below(const char* dir, bool project = false) { Tree t, r = tree(dir); for (auto& [n, v] : r) { const std::string s = n.substr(strlen(dir) + 1); if (project && (s.rfind("Assets", 0) == 0 || s == "archive.txt" || s.rfind("patterns/twistedSounds", 0) == 0 || s.find("/._") != std::string::npos)) continue; t[s] = v; } return t; }

// An archive's folder is carried to another card
static void carry(Card* from, Card* to, const char* folder)
{
    static uint8_t* const box = shared<uint8_t>(16 << 20);
    start(from, [&] { uint8_t* p = box; for (auto& [n, v] : tree(folder)) { const uint32_t a = n.size(), b = v.size(); memcpy(p, &a, 4); memcpy(p + 4, &b, 4); memcpy(p + 8, n.data(), a); memcpy(p + 8 + a, v.data(), b); p += 8 + a + b; } memset(p, 0, 8); });
    start(to, [&] { for (uint8_t* p = box;;) { uint32_t a, b; memcpy(&a, p, 4); memcpy(&b, p + 4, 4); if (!a) break; put(std::string((char*)p + 8, a), Bytes(p + 8 + a, p + 8 + a + b)); p += 8 + a + b; } });
}
constexpr char kArchive[] = "Project Archives/Jungle One";

static void testCheck(int kind)
{
    Card* c = newCard(kind); fillSource(c, true); Card* before = copyOf(c);
    start(c, [&] {
        const Tree was = tree("Projects"), tables = tree("Crafty/Wavetables");
        CHECK(run(Op::kCheck, kJungle) == State::kDone, "%s %s", out->first, out->second); CHECK(strstr(out->first, "complete"), "%s | %s", out->first, out->second); CHECK(strstr(out->second, "(4 files)"), "%s", out->second);
        const std::string t = readText(out->report); for (const char* w : { "Growl.wav", "MINE1", "BANK1", "BNK2 V07", "2 patterns, 2 instruments (1 streamed)", "ACD" }) CHECK(t.find(w) != std::string::npos, "'%s' is not in the report:\n%s", w, t.c_str());
        CHECK(run(Op::kCheck, "Projects/Sub/Plain") == State::kDone && strstr(out->second, "all it needs"), "%s %s", out->first, out->second);
        CHECK(run(Op::kCheck, "Projects/Gone") == State::kDone && strstr(out->second, "1 damaged, 2 missing"), "%s | %s\n%s", out->first, out->second, readText(out->report).c_str());
        CHECK(run(Op::kCheck, "Projects/Damaged") == State::kDone && strstr(out->second, "5 damaged"), "%s | %s\n%s", out->first, out->second, readText(out->report).c_str());
        CHECK(run(Op::kCheckAll, "Projects") == State::kDone && strstr(out->first, "5 projects, 2 with problems"), "%s", out->first); const std::string all = readText(out->report); for (const char* w : { "Sub/Plain", "Damaged", "Two Parts" }) CHECK(all.find(w) != std::string::npos, "%s", w);
        CHECK(run(Op::kCheck, "Samples") == State::kError, "no project"); CHECK(run(Op::kRestore, kJungle) == State::kError, "no archive"); CHECK(run(Op::kCheckAll, "Projects", true, 9) == State::kIdle, "cancel");
        sameBut(was, tree("Projects"), {}, "check"); sameBut(tables, tree("Crafty/Wavetables"), {}, "check"); CHECK(!fs->exists("TWFILEOP.TMP"), "journal"); CHECK(told.empty(), "told");
    });
    freeCard(before); freeCard(c);
}

static void testRound(int kind, int how) // how: 0 a clean card, 1 one with other files in the same places, 2 the same card
{
    Card* a = newCard(kind); fillSource(a);
    uint64_t want[2];
    start(a, [&] { sounds(kJungle); }); memcpy(want, out->sound, sizeof want); CHECK(want[0] != want[1], "sounds");
    start(a, [&] {
        const Tree was = tree("Projects"); CHECK(run(Op::kCollect, kJungle) == State::kDone, "collect: %s %s", out->first, out->second); CHECK(out->asked && strstr(out->ask2, "All that it needs"), "%s | %s", out->ask1, out->ask2); CHECK(strstr(out->second, "Complete"), "%s", out->second);
        sameBut(was, tree("Projects"), {}, "the project"); sameBut(below(kJungle, true), below(kArchive, true), { "project.mt" }, "the archive"); CHECK(pathIn(kArchive) == kArchive, "the archive leads to %s", pathIn(kArchive).c_str());
        CHECK(fs->exists("Project Archives/Jungle One/Assets/Crafty/Wavetables/Basses/Growl.wav"), "asset"); CHECK(!fs->exists("Project Archives/Jungle One/instruments/._1 Kick.pti"), "dot file");
        CHECK(run(Op::kVerify, kArchive) == State::kDone && strstr(out->first, "whole"), "%s %s", out->first, out->second);
        CHECK(run(Op::kCollect, kJungle) == State::kDone && fs->exists("Project Archives/Jungle One_2/archive.txt") + fs->exists("Project Archives/Jungle One_1/archive.txt") == 1, "a second archive: %s", out->first);
    });
    Card* b = how == 2 ? a : newCard(kind); uint64_t others[2] = {};
    if (how == 1)
        start(b, [&] { // every number and place is another thing's here
            put("Crafty/Wavetables/Basses/Growl.wav", wave(9)); put("Crafty/Wavetables/Aaa.wav", wave(11)); put("Crafty/Wavetables/Bbb.wav", wave(12)); put("Crafty/Crafty Synth.user", userFile(6, 9, 2)); put("DX7/aaa.syx", dxBank(4)); put("DX7/bbb.syx", dxBank(5)); put("DX7/Sub/ccc.syx", dxBank(6)); basics("Projects/Jungle One"); wait();
            put("Projects/Jungle One/0.patch", patch(kCrafty, CR_NP + 3, { { 0, float(CR_NFACTORY + 9) }, { kTable1, float(twisted_tables::idOf("Basses/Growl.wav")) }, { CR_W2BANK + 1, float(bankValue(CR_W2BANK + 1, 1)) } })); // bank 2: Bbb.wav
            put("Projects/Jungle One/1.patch", patch(kDx, 12, { { 0, float(twisted_dx::factory() + 64 + 3) } })); sounds("Projects/Jungle One");
        });
    memcpy(others, out->sound, sizeof others);
    if (b != a) carry(a, b, kArchive);
    const char* const back = how == 0 ? "Projects/Jungle One" : how == 1 ? "Projects/Jungle One_1" : "Projects/Jungle One_1"; static char made[100]; (void)back;
    char* const name = shared<char>(4096);
    start(b, [&] {
        const Tree was = tree(""); told.clear(); CHECK(run(Op::kRestore, kArchive) == State::kDone, "restore: %s | %s", out->first, out->second); CHECK(out->asked && strstr(out->ask2, how == 2 ? "0 of its" : "4 of its"), "%s | %s", out->ask1, out->ask2); CHECK(strstr(out->second, "Complete"), "%s | %s", out->first, out->second);
        strcpy(name, strstr(out->first, "Projects/")); CHECK(told.size() == 1 && told[0].substr(told[0].find('>') + 1) == name, "told %zu", told.size());
        const Tree now = tree(""); for (auto& [n, v] : was) { if (n == "Crafty/TableIndex.txt") continue; auto i = now.find(n); CHECK(i != now.end() && i->second == v, "%s was changed", n.c_str()); }
        sameBut(below(kArchive, true), below(name, true), { "0.patch", "1.patch", "project.mt" }, "restored"); CHECK(pathIn(name) == name, "the project leads to %s", pathIn(name).c_str()); CHECK(!fs->exists("TWFILEOP.TMP"), "journal"); CHECK(now.size() > was.size(), "files");
        CHECK(run(Op::kCheck, name) == State::kDone && strstr(out->first, "complete"), "%s | %s\n%s", out->first, out->second, readText(out->report).c_str());
    });
    start(b, [&] { sounds(name); }); CHECK(out->sound[0] == want[0], "CRAFTY sounds different (card %d, %d)", kind, how); CHECK(out->sound[1] == want[1], "DX7 sounds different (card %d, %d)", kind, how);
    if (how == 1) { start(b, [&] { sounds("Projects/Jungle One"); }); CHECK(out->sound[0] == others[0] && out->sound[1] == others[1], "another project's sound was changed"); }
    // once more: everything is here now, nothing is added
    start(b, [&] { Tree was = tree("DX7"); const size_t user = tree("Crafty").size(); CHECK(run(Op::kRestore, kArchive) == State::kDone, "again: %s %s", out->first, out->second); if (how == 2) CHECK(strstr(out->ask2, "0 of its"), "%s", out->ask2); CHECK(was == tree("DX7"), "DX7"); if (how != 1) CHECK(user == tree("Crafty").size(), "Crafty"); });
    munmap(name, 4096); (void)made; if (b != a) freeCard(b); freeCard(a);
}

static void testParts(int kind) // the same file for two parts, from the main folder; one that was missing
{
    Card* a = newCard(kind); fillSource(a, true); uint64_t want[2]; start(a, [&] { sounds("Projects/Two Parts"); }); memcpy(want, out->sound, sizeof want);
    start(a, [&] { CHECK(run(Op::kCollect, "Projects/Two Parts") == State::kDone, "%s", out->first); CHECK(run(Op::kCollect, "Projects/Gone") == State::kDone, "%s", out->first); CHECK(strstr(out->second, "Not complete: 1 damaged, 2 missing"), "%s", out->second); CHECK(strstr(out->ask2, "1 damaged, 2 missing"), "%s", out->ask2); });
    Card* b = newCard(kind); start(b, [&] { put("Crafty/Wavetables/Aaa.wav", wave(20)); put("Crafty/Wavetables/Zzz.wav", wave(21)); wait(); });
    carry(a, b, "Project Archives/Two Parts"); carry(a, b, "Project Archives/Gone");
    start(b, [&] {
        CHECK(run(Op::kRestore, "Project Archives/Two Parts") == State::kDone && strstr(out->second, "Complete"), "%s %s", out->first, out->second); CHECK(fs->exists("Crafty/Wavetables/Restored/Reese.wav") && !fs->exists("Crafty/Wavetables/Reese.wav"), "place"); CHECK(tree("Crafty/Wavetables").size() == 4, "%zu wavetables", tree("Crafty/Wavetables").size());
        CHECK(run(Op::kRestore, "Project Archives/Gone") == State::kDone && strstr(out->second, "3 of its sounds are not here"), "%s | %s", out->first, out->second); CHECK(strstr(out->ask2, "2 missing"), "%s", out->ask2);
    });
    start(b, [&] { wait(); FIL f; UINT n; Bytes p(4000); f_open(&f, "Projects/Gone/0.patch", FA_READ); f_read(&f, p.data(), p.size(), &n); f_close(&f); float v; memcpy(&v, &p[2 + kTable1 * 2 + 3], 4); const char* w = twisted_tables::path((int)v); CHECK(w && !strcmp(w, "Basses/Unused.wav") && !twisted_tables::isPresent((int)v), "the missing file's number is %s's", w ? w : "none"); });
    start(b, [&] { sounds("Projects/Two Parts"); }); CHECK(out->sound[0] == want[0] && out->sound[1] == want[1], "two parts sound different");
    freeCard(b); freeCard(a);
}

static void testDamage(int kind)
{
    { // the companion of an instrument with more than 48 slices: missing, damaged, of another instrument
        Card* s = newCard(kind); fillSource(s); const std::string file = std::string(kJungle) + "/patterns/twistedSlices"; const Bytes good = moreSlices(1);
        for (int how = 0; how < 56; how++) { Card* c = copyOf(s); start(c, [&] { if (how == 1) f_unlink(file.c_str()); else if (how == 2) put(file, moreSlices(4)); else if (how > 2) { Bytes b = good; b[how - 3 < 52 ? how - 3 : 0] ^= how == 9 ? 0 : 4; put(file, b); } const bool whole = how == 0 || how == 9 || how == 10; CHECK(run(Op::kCheck, kJungle) == State::kDone, "%s", out->first); CHECK((readText(out->report).find("slices 49 to 64 are missing or damaged") == std::string::npos) == whole, "%d: %s", how, readText(out->report).c_str()); }); freeCard(c); } freeCard(s); }
    Card* a = newCard(kind); fillSource(a); start(a, [&] { CHECK(run(Op::kCollect, kJungle) == State::kDone, "%s", out->first); });
    start(a, [&] {
        const Tree good = tree(kArchive), all = tree("Projects"), crafty = tree("Crafty"), dx = tree("DX7"); int n = 0;
        for (auto& [name, v] : good) // one bit of every file, a cut and a missing file
        {
            for (int how = 0; how < 3; how++) { Bytes bad = v; if (how == 0) bad[bad.size() * 2 / 3] ^= 4; if (how == 1) bad.resize(bad.size() / 2); how == 2 ? (void)f_unlink(name.c_str()) : (void)put(name, bad); CHECK(run(Op::kRestore, kArchive) == State::kError, "%s (%d) was restored", name.c_str(), how); n++; } put(name, v);
        }
        CHECK(run(Op::kVerify, kArchive) == State::kDone, "whole again: %s", out->first); CHECK(all == tree("Projects") && crafty == tree("Crafty") && dx == tree("DX7"), "a damaged archive has changed the card"); CHECK(n > 25, "%d", n);
        // a list that points outside, and one of a newer format
        std::string list = readText("Project Archives/Jungle One/archive.txt"); for (auto [x, y] : { std::pair{ "\tpatterns/pattern_01.mtp", "\t../../../DX7/first.syx" }, std::pair{ "archive\t1", "archive\t2" } }) { std::string l = list; l.replace(l.find(x), strlen(x), y); put("Project Archives/Jungle One/archive.txt", Bytes(l.begin(), l.end())); CHECK(run(Op::kRestore, kArchive) == State::kError, "%s", y); }
        put("Project Archives/Jungle One/archive.txt", Bytes(list.begin(), list.end()));
        for (int k = 0; k < 90; k += 3) { const size_t before = tree("").size(); if (run(k % 2 ? Op::kCollect : Op::kRestore, k % 2 ? kJungle : kArchive, true, k) == State::kIdle) CHECK(tree("").size() >= before && !fs->exists("TWFILEOP.TMP") && !fs->exists("Projects/~COPYING.TMP") && !fs->exists("Project Archives/~COPYING.TMP"), "cancel at %d left something", k); }
        CHECK(run(Op::kRestore, kArchive, false) == State::kIdle, "no");
    });
    // full cards: what fits is known before, what no longer fits leaves nothing
    start(a, [&] { uint64_t free; uint32_t c; fs->getFreeSpace(free, c); put("fill.bin", Bytes(free - 200 * 1024)); const Tree was = tree(""); CHECK(run(Op::kCollect, kJungle) == State::kError && strstr(out->first, "space"), "%s", out->first); CHECK(run(Op::kRestore, kArchive) == State::kError, "%s", out->first); CHECK(was.size() == tree("").size(), "left something"); });
    freeCard(a);
}

static void testPower(int kind, bool all)
{
    Card* a = newCard(kind); fillSource(a); start(a, [&] { CHECK(run(Op::kCollect, kJungle) == State::kDone, "%s", out->first); }); uint64_t want[2]; start(a, [&] { sounds(kJungle); }); memcpy(want, out->sound, sizeof want);
    Card* b = newCard(kind); start(b, [&] { put("Crafty/Crafty Synth.user", userFile(6, 9, 2)); put("DX7/aaa.syx", dxBank(4)); wait(); }); carry(a, b, kArchive); int cuts = 0, made[2] = {};
    for (int which = 0; which < 2; which++)
    {
        const Card* from = which ? b : a; const char* const folder = which ? "Projects" : "Project Archives"; const char* const src = which ? kArchive : kJungle; const Op op = which ? Op::kRestore : Op::kCollect;
        Card* c = copyOf(from); start(c, [&] { run(op, src); }); const long sectors = out->sectors; freeCard(c);
        for (long k = 0; k < sectors; k += all ? 1 : k < 60 || k > sectors - 60 ? 7 : sectors / 25 + 1)
        {
            c = copyOf(from); cuts++;
            start(c, [&] { run(op, src); }, k);
            start(c, [&] {
                const Tree now = tree(""); int whole = 0; CHECK(!fs->exists("TWFILEOP.TMP"), "journal, cut at %ld", k);
                for (auto& [n, v] : now) { CHECK(n.find("~COPYING") == std::string::npos && n.find("~REPLACE") == std::string::npos, "%s is left, cut at %ld", n.c_str(), k); if (n.rfind(folder, 0) == 0 && n.size() > 11 && n.substr(n.size() - 11) == "/project.mt") whole++; }
                const int newest = whole - (which ? 0 : 1); CHECK(newest == 0 || newest == 1, "%d made", newest); made[which] += newest;
                if (!which && newest) CHECK(run(Op::kVerify, "Project Archives/Jungle One_1") == State::kDone, "cut at %ld: %s %s", k, out->first, out->second);
                CHECK(run(op, src) == State::kDone && strstr(out->second, "Complete"), "cut at %ld, then again: %s %s", k, out->first, out->second); if (which) CHECK(run(Op::kCheck, strcpy(new char[100], "Projects/Jungle One")) == State::kDone && strstr(out->first, "complete"), "cut at %ld: %s", k, out->second);
            });
            if (which) { start(c, [&] { sounds("Projects/Jungle One"); }); CHECK(out->sound[0] == want[0] && out->sound[1] == want[1], "cut at %ld: sound", k); }
            freeCard(c);
        }
        printf("  power cuts, %s: %ld sectors\n", which ? "restore" : "collect", sectors);
    }
    printf("  %d cuts\n", cuts); freeCard(a); freeCard(b);
}

static void testRelink(int kind)
{
    Card* a = newCard(kind); fillSource(a); uint64_t want[2]; start(a, [&] { sounds("Projects/Two Parts"); }); memcpy(want, out->sound, sizeof want);
    start(a, [&] { CHECK(run(Op::kRelink, "Projects/Two Parts") == State::kDone && !out->asked && strstr(out->first, "Nothing is missing"), "%s", out->first); f_mkdir("Crafty/Wavetables/New Place"); CHECK(f_rename("Crafty/Wavetables/Reese.wav", "Crafty/Wavetables/New Place/Reese.wav") == FR_OK, "rename"); });
    Card* moved = copyOf(a);
    start(a, [&] { wait(); Tree was = tree(""); was.erase("Project Reports/Two Parts.txt"); CHECK(run(Op::kRelink, "Projects/Two Parts", false) == State::kIdle && out->asked && strstr(out->ask2, "New Place/Reese.wav"), "%s | %s", out->ask1, out->ask2); sameBut(was, [] { Tree t = tree(""); t.erase("Project Reports/Two Parts.txt"); return t; }(), {}, "not relinked"); });
    start(a, [&] { const Tree was = tree("Projects"); CHECK(run(Op::kRelink, "Projects/Two Parts") == State::kDone && strstr(out->first, "2 relinked, 0 still"), "%s | %s", out->first, out->second); Tree now = tree("Projects"); CHECK(now.erase("Projects/Two Parts/patterns/twistedSounds") == 1 && now.erase("Projects/Two Parts/patterns/twistedSounds.bak") == 1, "no record of its sounds"); sameBut(was, now, { "Projects/Two Parts/0.patch", "Projects/Two Parts/1.patch" }, "relinked"); });
    start(a, [&] { sounds("Projects/Two Parts"); }); CHECK(out->sound[0] == want[0] && out->sound[1] == want[1], "relinked, it sounds different"); const long sectors = 60;
    for (long k = 0; k < sectors; k += 3) { Card* c = copyOf(moved); start(c, [&] { run(Op::kRelink, "Projects/Two Parts"); }, k); start(c, [&] { CHECK(run(Op::kRelink, "Projects/Two Parts") == State::kDone && (strstr(out->first, "0 still") || strstr(out->first, "Nothing")), "cut at %ld: %s", k, out->first); }); start(c, [&] { sounds("Projects/Two Parts"); }); CHECK(out->sound[0] == want[0] && out->sound[1] == want[1], "cut at %ld: sound", k); freeCard(c); }
    start(a, [&] { f_unlink("Crafty/Wavetables/New Place/Reese.wav"); put("Crafty/Wavetables/One/Reese.wav", wave(30)); put("Crafty/Wavetables/Two/Reese.wav", wave(31)); }); start(a, [&] { CHECK(run(Op::kRelink, "Projects/Two Parts") == State::kDone && !out->asked && strstr(out->first, "0 relinked, 2 still"), "%s", out->first); CHECK(readText(out->report).find("2 files have this name") != std::string::npos, "report"); });
    { // nowhere on the card, but in an archive or in a backup; several of its name, one of them in its folder
        constexpr char kTwo[] = "Projects/Two Parts"; Card* b = newCard(kind); fillSource(b); uint64_t was[2]; start(b, [&] { openProject(kTwo); saveProject(kTwo); sounds(kTwo); }); memcpy(was, out->sound, sizeof was);
        for (const bool archive : { true, false })
        {
            Card* c = copyOf(b); start(c, [&] { CHECK(run(archive ? Op::kCollect : Op::kBackup, kTwo) == State::kDone, "%s", out->first); f_unlink("Crafty/Wavetables/Reese.wav"); if (!archive) { put("Projects/Two Parts/more.txt", noise(99, 1)); } }); Card* lost = copyOf(c);
            start(c, [&] { if (!archive) run(Op::kBackup, kTwo); const Tree t = tree("Projects"); CHECK(run(Op::kRelink, kTwo, false) == State::kIdle && strstr(out->ask2, archive ? "Bring it back from Two Parts" : "Bring it back from backup 1"), "%s | %s", out->ask1, out->ask2); CHECK(!fs->exists("Crafty/Wavetables/Reese.wav"), "without a yes");
                CHECK(run(Op::kRelink, kTwo) == State::kDone && strstr(out->first, "1 brought back, 0 relinked, 0 missing"), "%s | %s\n%s", out->first, out->second, readText(out->report).c_str()); CHECK(fs->exists("Crafty/Wavetables/Reese.wav") && tree("Projects") == t, "the project itself stays"); });
            start(c, [&] { sounds(kTwo); }); CHECK(out->sound[0] == was[0] && out->sound[1] == was[1], "brought back, it sounds different");
            for (long k = 0; k < 40; k += 3) { Card* d = copyOf(lost); start(d, [&] { run(Op::kRelink, kTwo); }, k); start(d, [&] { CHECK(run(Op::kRelink, kTwo) == State::kDone && (strstr(out->first, "1 brought back") || strstr(out->first, "Nothing")), "cut %ld: %s", k, out->first); }); start(d, [&] { sounds(kTwo); }); CHECK(out->sound[0] == was[0] && out->sound[1] == was[1], "cut %ld", k); freeCard(d); }
            if (archive) start(lost, [&] { put("Project Archives/Two Parts/Assets/Crafty/Wavetables/Reese.wav", wave(77)); CHECK(run(Op::kRelink, kTwo) == State::kDone && !out->asked && strstr(out->first, "still missing"), "another file of this name was offered: %s", out->ask2); });
            freeCard(lost); freeCard(c);
        }
        freeCard(b);
    }
    freeCard(moved); freeCard(a);
}

// TG-177: the card's banks change, the project's sounds don't
static uint64_t playedFromStart(const char* file, bool late) // the voice is made and set before the card's lists were read, as when the Tracker starts (TWP-090)
{
    if (!late) wait();
    const Bytes b = Files::get(file); auto type = createFmSynth(); Patch::Metadata m{}; alignas(16) static unsigned char none[256]; type->createMetadata(*reinterpret_cast<Patch*>(none), m); auto v = type->createVoice(0); int id = 0; for (size_t i = 2; i < b.size(); id++) { if (b[i + 1] == 5) { float x; memcpy(&x, &b[i + 3], 4); v->onParamChange(id, x); } i += 2 + b[i + 1]; }
    wait(); InstrumentVoice::InstrumentVoiceContext ctx{ 120.0f }; std::array<sample_t, kAudioBufferSize> l{}, r{}; std::span<AudioBufferRef> aux{}; uint64_t h = 14695981039346656037ull;
    const auto block = [&](bool count) { l.fill(0); r.fill(0); v->renderVoiceAudio(ctx, std::nullopt, AudioBufferStereoRef{ AudioBufferRef(l), AudioBufferRef(r) }, aux); if (count) for (auto* a : { &l, &r }) for (float x : *a) { uint32_t u; memcpy(&u, &x, 4); h = (h ^ u) * 1099511628211ull; } };
    MidiEvent e{}; e.type = MidiEvent::Type::kNoteOn; e.data.note.note = 45; e.data.note.velocity = 100; v->onMidiEvent(ctx, e); for (int i = 0; i < 200; i++) block(true); return h;
}
static void testPlaces(int kind)
{
    Card* a = newCard(kind); fillSource(a); uint64_t want[2], got[2]; const auto play = [&](Card* c, const char* dir) { static project_sounds::Result* const r = shared<project_sounds::Result>(4096); start(c, [&, dir] { *r = sounds(dir); }); memcpy(got, out->sound, sizeof got); return *r; };
    play(a, kJungle); memcpy(want, got, sizeof want);
    start(a, [&] { out->sound[2] = playedFromStart("Projects/Jungle One/1.patch", false); }); const uint64_t known = out->sound[2]; start(a, [&] { out->sound[2] = playedFromStart("Projects/Jungle One/1.patch", true); }); start(a, [&] { out->sound[1] = playedFromStart("Projects/Sub/Plain/2.patch", false); }); CHECK(known != out->sound[1], "the test plays an empty voice"); CHECK(out->sound[2] == known, "a DX7 voice set before the banks were read plays another sound");
    Card* plain = copyOf(a); // a project saved by older firmware: no record
    start(a, [&] { openProject(kJungle); saveProject(kJungle); CHECK(fs->exists("Projects/Jungle One/patterns/twistedSounds"), "no record"); const Bytes was = Files::get("Workspace/patterns/twistedSounds"); const long w = sectorsWritten; saveProject(kJungle); CHECK(was == Files::get("Workspace/patterns/twistedSounds"), "record twice"); (void)w; });
    const auto change = [&](Card* c) { start(c, [&] { put("DX7/aaa.syx", dxBank(4)); put("Crafty/Wavetables/AAAA.wav", wave(11)); Bytes u = userFile(6, 9, 1); const Bytes n = userFile(3, 9, 2); memcpy(&u[CR_FL_PRESETS + 9 * CR_PATCH_BYTES], &n[CR_FL_PRESETS + 9 * CR_PATCH_BYTES], CR_PATCH_BYTES); memcpy(&u[CR_FL_BANKS + 3 * CR_SECTOR], &userFile(6, 9, 1)[CR_FL_BANKS + 6 * CR_SECTOR], CR_SECTOR); memcpy(&u[CR_FL_BANKS + 6 * CR_SECTOR], &n[CR_FL_BANKS + 3 * CR_SECTOR], CR_SECTOR); put("Crafty/Crafty Synth.user", u); }); };
    change(plain); play(plain, kJungle); CHECK(got[0] != want[0] && got[1] != want[1], "the test's card doesn't change the sounds of a project without a record");
    Card* moved = copyOf(a); change(moved); auto r = play(moved, kJungle); CHECK(got[0] == want[0], "CRAFTY plays another sound after the banks moved"); CHECK(got[1] == want[1], "DX7 plays another sound after the banks moved"); CHECK(r.moved == 2 && r.kept == 1 && r.lost == 0, "moved %d kept %d lost %d", r.moved, r.kept, r.lost);
    start(moved, [&] { openProject(kJungle); saveProject("Projects/Again"); }); r = play(moved, "Projects/Again"); CHECK(got[0] == want[0] && got[1] == want[1], "saved with its new places it plays another sound");
    // the lists are read again while the project is open
    Card* live = copyOf(a); start(live, [&] { openProject(kJungle); const uint32_t g = project_engines::generation(); put("DX7/aaa.syx", dxBank(4)); project_engines::rescan(); wait(); CHECK(project_engines::generation() != g, "generation"); Files p("Workspace"); project_sounds::put(fs, "Workspace/patterns/twistedSounds", p, workBytes); for (int i = 0; i < 2; i++) out->sound[i] = sound(std::string("Workspace/") + char('0' + i) + ".patch"); }); CHECK(out->sound[0] == want[0] && out->sound[1] == want[1], "a bank that arrives while the project is open");
    // banks and voices are gone, every place is taken by others
    Card* full = newCard(kind); start(full, [&] { for (int i = 0; i < 8; i++) put("DX7/b" + std::to_string(i) + ".syx", dxBank(10 + i)); for (int i = 0; i < 40; i++) { char n[60]; snprintf(n, 60, "Crafty/Wavetables/w%02d.wav", i); put(n, wave(3 + i, 1)); } put("Crafty/Wavetables/Basses/Growl.wav", wave(50)); wait(); for (const char* n : { "/0.patch", "/1.patch" }) (void)n; });
    start(a, [&] { CHECK(run(Op::kCollect, kJungle) == State::kDone, "%s", out->first); }); carry(a, full, kArchive);
    start(full, [&] { const Tree dx = tree("DX7"); CHECK(run(Op::kRestore, kArchive) == State::kDone, "%s %s", out->first, out->second); CHECK(dx == tree("DX7"), "DX7 folder"); CHECK(!fs->exists("Crafty/Crafty Synth.user"), "user file"); });
    r = play(full, "Projects/Jungle One"); CHECK(got[1] == want[1], "8 banks are taken: the DX7 voice is another one"); CHECK(r.kept == 2 && r.lost == 1, "moved %d kept %d lost %d", r.moved, r.kept, r.lost); CHECK(got[0] != want[0], "32 banks are taken");
    start(full, [&] { openProject("Projects/Jungle One"); Files p("Workspace"); int t, c; static float v[256]; static bool s[256]; p.read(0, t, v, s, c); CHECK(v[CR_W2BANK + 1] == 1.0f, "the bank without a place: %f", v[CR_W2BANK + 1]); });
    // the folder is copied by computer, without an archive
    Card* other = newCard(kind); start(other, [&] { put("Crafty/Wavetables/Aaa/Other.wav", wave(30)); put("Crafty/Wavetables/Basses/Growl.wav", wave(2)); put("DX7/x.syx", dxBank(7)); wait(); }); carry(a, other, kJungle); r = play(other, kJungle); CHECK(got[0] == want[0] && got[1] == want[1], "a folder copied to another card sounds different"); CHECK(r.lost == 0, "lost %d", r.lost);
    // a damaged record is no record; a patch that other firmware has changed counts as it is
    start(a, [&] {
        const Bytes good = Files::get("Projects/Jungle One/patterns/twistedSounds"); static project_sounds::Entry e[project_sounds::kMost]; CHECK(project_sounds::load(fs, "Projects/Jungle One/patterns/twistedSounds", e, project_sounds::kMost) == 4, "entries");
        for (size_t i = 0; i < good.size(); i += i < 1100 ? 1 : 97) { Bytes bad = good; bad[i] ^= 1 << (i % 8); put("x", bad); CHECK(project_sounds::load(fs, "x", e, project_sounds::kMost) == -1, "byte %zu is damaged and was not noticed", i); }
        for (size_t n = 0; n < good.size(); n += 211) { put("x", Bytes(good.begin(), good.begin() + n)); CHECK(project_sounds::load(fs, "x", e, project_sounds::kMost) == -1, "cut at %zu", n); }
        openProject(kJungle); Files p("Workspace"); p.write(1, 0, float(twisted_dx::factory() + 3)); put("DX7/aaa.syx", dxBank(4)); project_engines::rescan(); wait(); project_sounds::put(fs, "Workspace/patterns/twistedSounds", p, workBytes); int t, c; static float v[256]; static bool s[256]; p.read(1, t, v, s, c); CHECK(v[0] == float(twisted_dx::factory() + 3), "a changed patch was changed back");
    });
    // power cuts while it is written: the old one, the new one or none, never half of one
    start(a, [&] { openProject(kJungle); Files p("Workspace"); p.write(1, 0, float(twisted_dx::factory() + 40)); project_sounds::record(fs, "Workspace/patterns/twistedSounds", p, workBytes); }); const long sectors = out->sectors;
    for (long k = 0; k < sectors; k += 3) { Card* c = copyOf(a); start(c, [&] { openProject(kJungle); Files p("Workspace"); p.write(1, 0, float(twisted_dx::factory() + 40)); project_sounds::record(fs, "Workspace/patterns/twistedSounds", p, workBytes); }, k); r = play(c, kJungle); CHECK(got[0] == want[0] && got[1] == want[1], "power cut at %ld", k); start(c, [&] { static project_sounds::Entry e[project_sounds::kMost]; const int n = project_sounds::load(fs, "Workspace/patterns/twistedSounds", e, project_sounds::kMost); CHECK(n == 4 || n == -1, "%d", n); }); freeCard(c); }
    for (Card* c : { a, plain, moved, live, full, other }) freeCard(c);
}
static int filesIn(const char* dir) { return (int)tree(dir).size(); }
// TG-172: how much the backups take, and deleting those before the highlighted one
static void testTidy(int kind, bool all)
{
    constexpr char kPool[] = "Project Backups/Jungle One"; Card* a = newCard(kind); fillSource(a, true); static uint64_t want[5][2];
    start(a, [&] { for (int v = 1; v <= 5; v++) { Bytes b = Files::get("Projects/Jungle One/instruments/instrument_01.pti"); if (v > 1) { for (size_t i = 400; i < b.size(); i += 7) b[i] = uint8_t(b[i] + v); put("Projects/Jungle One/instruments/instrument_01.pti", b); } put("Projects/Jungle One/note.txt", noise(30000, 50 + v)); CHECK(run(Op::kBackup, kJungle) == State::kDone, "backup %d: %s", v, out->first); } });
    (void)want; const auto five = [&] { Tree t; for (auto& [n, v] : tree("Projects/Jungle One")) t[n] = v; return t; }; static long* const files = shared<long>(64); start(a, [&] { files[0] = filesIn((std::string(kPool) + "/Files").c_str()); });
    start(a, [&] { const Tree was = tree("Project Backups"); CHECK(run(Op::kTidy, kPool) == State::kDone && strstr(out->first, "5 backups of Jungle One") && !out->asked, "%s | %s", out->first, out->second); CHECK(run(Op::kTidy, "Project Backups/Jungle One/0001.txt") == State::kDone && strstr(out->first, "Nothing is older"), "%s", out->first); CHECK(run(Op::kTidy, "Project Backups/Jungle One/0004.txt", false) == State::kIdle && strstr(out->ask1, "Delete 3 backups older than 4"), "%s | %s", out->ask1, out->ask2); CHECK(was == tree("Project Backups"), "looking or No changed something"); });
    const auto good = [&](const char* what, long k) { const Tree was = five(); for (const char* v : { "0004.txt", "0005.txt" }) { const std::string one = std::string(kPool) + "/" + v; CHECK(run(Op::kVerify, one.c_str()) == State::kDone && strstr(out->first, "is whole"), "%s %ld: %s: %s | %s", what, k, v, out->first, out->second); } (void)was; };
    Card* c = copyOf(a); start(c, [&] { CHECK(run(Op::kTidy, "Project Backups/Jungle One/0004.txt") == State::kDone && strstr(out->first, "3 old backups deleted"), "%s | %s", out->first, out->second); CHECK(!fs->exists("Project Backups/Jungle One/0003.txt") && fs->exists("Project Backups/Jungle One/0004.txt"), "lists"); files[1] = filesIn((std::string(kPool) + "/Files").c_str()); CHECK(files[1] < files[0], "%ld %ld", files[0], files[1]); good("tidied", 0); CHECK(run(Op::kBackup, kJungle) == State::kDone && strstr(out->first, "has not changed"), "%s", out->first); });
    const long sectors = out->sectors; freeCard(c); int cuts = 0;
    c = copyOf(a); start(c, [&] { run(Op::kTidy, "Project Backups/Jungle One/0004.txt"); }); const long most = out->sectors; freeCard(c); (void)sectors;
    for (long k = 0; k < most; k += all ? 1 : most / 24 + 1) { c = copyOf(a); cuts++; start(c, [&] { run(Op::kTidy, "Project Backups/Jungle One/0004.txt"); }, k); start(c, [&] { good("cut", k); CHECK(run(Op::kTidy, "Project Backups/Jungle One/0004.txt") == State::kDone, "%s", out->first); good("again", k); // A name that lies across two sectors of the folder can be cut in half: that file has only its short name then. It is left where it is, as any file that Tidy does not know
              int halves = 0; for (auto& [n, v] : tree((std::string(kPool) + "/Files").c_str())) halves += n.find('~') != std::string::npos; CHECK(halves <= 1 && filesIn((std::string(kPool) + "/Files").c_str()) == files[1] + halves, "cut %ld: files that nobody needs", k); }); freeCard(c); }
    { // TG-180: names. They keep a backup, can be changed and taken away, and are the backup for every button
        constexpr char kTwo[] = "Project Backups/Jungle One/0002.txt", kNamed[] = "Project Backups/Jungle One/0002 Before the mix.txt"; char name[41];
        c = copyOf(a); start(c, [&] {
            CHECK(!ProjectJob::backupName(fs, kTwo, name, sizeof(name)) && ProjectJob::nameBackup(fs, kTwo, " First try ") == nullptr && ProjectJob::backupName(fs, kTwo, name, sizeof(name)) && !strcmp(name, "First try"), "\"%s\"", name);
            CHECK(ProjectJob::nameBackup(fs, "Project Backups/Jungle One/0002 First try.txt", "Before the mix") == nullptr && fs->exists(kNamed) && !fs->exists("Project Backups/Jungle One/0002 First try.txt"), "a second name");
            CHECK(ProjectJob::isBackup(fs, kNamed) == 2 && ProjectJob::isBackup(fs, kPool) == 5 && ProjectJob::nameBackup(fs, kPool, "Latest") == nullptr && fs->exists("Project Backups/Jungle One/0005 Latest.txt"), "numbers");
            CHECK(ProjectJob::nameBackup(fs, kNamed, std::string(41, 'x').c_str()) != nullptr && ProjectJob::nameBackup(fs, "Projects/Jungle One", "x") != nullptr && ProjectJob::nameBackup(fs, "Project Backups/Jungle One/0009.txt", "x") != nullptr, "refused");
            CHECK(run(Op::kVerify, kNamed) == State::kDone && strstr(out->first, "Backup 2 is whole"), "%s", out->first);
            CHECK(run(Op::kTidy, "Project Backups/Jungle One/0004.txt") == State::kDone && strstr(out->ask1, "Delete 2 backups older than 4") && strstr(out->ask2, "named"), "%s | %s", out->ask1, out->ask2);
            CHECK(fs->exists(kTwo) && !fs->exists("Project Backups/Jungle One/0001.txt") && !fs->exists("Project Backups/Jungle One/0003.txt"), "kept"); good("named", 0);
            CHECK(run(Op::kRestore, kNamed) == State::kDone && strstr(out->ask1, "backup 2"), "%s | %s", out->first, out->second);
            CHECK(ProjectJob::nameBackup(fs, kNamed, "") == nullptr && !fs->exists(kNamed) && fs->exists(kTwo), "no name again");
            CHECK(run(Op::kTidy, "Project Backups/Jungle One/0004.txt") == State::kDone && !fs->exists(kTwo), "%s", out->first); }); freeCard(c);
    }
    c = copyOf(a); start(c, [&] { Bytes b = Files::get("Project Backups/Jungle One/0005.txt"); b[b.size() / 2] ^= 1; put("Project Backups/Jungle One/0005.txt", b); const Tree was = tree("Project Backups"); CHECK(run(Op::kTidy, "Project Backups/Jungle One/0004.txt") == State::kError, "a damaged list: %s", out->first); CHECK(was == tree("Project Backups"), "deleted though a list is damaged"); }); freeCard(c); freeCard(a);
    printf("  tidy: %d cuts\n", cuts);
}

// TG-170, 171: without being asked. Ten milliseconds for each time round the main loop
static void testAutomatic(int kind)
{
    Card* a = newCard(kind); fillSource(a, true); start(a, [&] {
        static uint32_t memory[AutoBackup::kMemory / 4 + 1]; static AutoBackup b; const ProjectJob::Host host{ tellPath, "1.25.0" }; AutoBackup::Now now{}; now.ms = 5000; now.mayRun = true; now.savedPath = kJungle; int done = 0, failed = 0; long steps = 0; const auto count = [&](const char* name) { int n = 0; char p[200]; for (int i = 1; i < 30; i++) { snprintf(p, sizeof p, "Project Backups/%s/%04d.txt", name, i); n += fs->exists(p); } return n; };
        const auto pass = [&](double seconds) { for (long i = 0; i < seconds * 100; i++) { now.ms += 10; steps += b.isBusy(); const auto s = b.service(fs, now, memory, host); done += s == AutoBackup::Said::kDone; failed += s == AutoBackup::Said::kFailed; CHECK(now.mayRun || !b.isBusy() || now.saving, "it works while it may not"); } };
        wait(); b.load(fs); CHECK(!b.get().onSave && b.get().minutes == 0, "on without being asked"); b.saved(1); pass(4000); CHECK(done == 0 && !fs->exists("Project Backups"), "off, and it works");
        CHECK(b.store(fs, { true, 0 }), "store"); AutoBackup other; other.load(fs); CHECK(other.get().onSave && other.get().minutes == 0, "settings"); CHECK(b.store(fs, { true, 10 }), "store"); other.load(fs); CHECK(other.get().onSave && other.get().minutes == 10, "settings"); CHECK(b.store(fs, { true, 0 }), "store");
        pass(60); CHECK(done == 0, "nothing was saved"); now.changes++; b.saved(now.changes); pass(2); CHECK(!b.isBusy(), "at once"); now.mayRun = false; pass(100); CHECK(count("Jungle One") == 0, "while it plays"); now.mayRun = true; pass(600); CHECK(done == 1 && count("Jungle One") == 1, "after the save: %d %s | %s", done, b.line1(), b.line2());
        b.saved(now.changes); pass(600); CHECK(done == 1 && count("Jungle One") == 1, "saved without a change: no new one, and no message");
        // It gives way at any step and goes on later
        put("Projects/Jungle One/new.bin", noise(300000, 8)); b.saved(++now.changes); int stops = 0; for (int i = 0; i < 400 && done == 1; i++) { now.mayRun = true; pass(3.1 + (i % 7) * 0.05 + i * 0.01); if (done == 1) { stops += b.isBusy(); now.mayRun = false; pass(0.05); } } CHECK(done == 2 && stops > 5 && count("Jungle One") == 2 && failed == 0, "%d done, %d stops, %d failed", done, stops, failed); CHECK(run(Op::kVerify, "Project Backups/Jungle One") == State::kDone && strstr(out->first, "is whole"), "%s", out->first);
        // The open project as it is now, not as it was saved
        now.mayRun = true; openProject(kJungle); { const Bytes p = Files::get("Projects/Jungle One/project.mt"); put("Workspace/project.mt", p); for (auto& [n, v] : tree("Projects/Jungle One")) if (n.find("/patterns/") != std::string::npos || n.find("/instruments/") != std::string::npos) { f_mkdir("Workspace/patterns"); f_mkdir("Workspace/instruments"); const std::string to = "Workspace" + n.substr(strlen("Projects/Jungle One")); if (!fs->exists(to.c_str())) put(to, v); } }
        CHECK(b.store(fs, { false, 5 }), "store"); b.opened(now.ms); pass(610); CHECK(count("Jungle One") == 2, "nothing has changed"); put("Workspace/unsaved.bin", noise(5000, 9)); now.changes++; pass(200); CHECK(count("Jungle One") == 2, "too early"); pass(200); CHECK(count("Jungle One") == 3, "after 5 minutes: %s | %s", b.line1(), b.line2()); pass(700); CHECK(count("Jungle One") == 3, "again without a change");
        CHECK(run(Op::kRestore, "Project Backups/Jungle One") == State::kDone, "%s", out->first); CHECK(fs->exists("Projects/Jungle One_1/unsaved.bin") && !fs->exists("Projects/Jungle One/unsaved.bin"), "restored");
        now.changes++; pass(299); for (int i = 0; i < 200; i++) { now.changes++; pass(1); } CHECK(count("Jungle One") == 3, "while the player works on it"); pass(60); CHECK(count("Jungle One") >= 3, "then"); now.savedPath = ""; put("Workspace/unsaved.bin", noise(5000, 10)); now.changes++; pass(700); CHECK(count("Not saved yet") == 1, "a project without a name");
        // the card goes, an error
        b.store(fs, { true, 0 }); now.savedPath = "Projects/Not there"; b.saved(++now.changes); failed = 0; pass(30); CHECK(failed == 1, "%d", failed); pass(20); CHECK(failed == 1, "again at once"); pass(40); CHECK(failed == 2, "after a minute"); printf("  automatic: %ld steps\n", steps);
    }); freeCard(a);
}

// The original stays known, whatever plays for it. A wavetable is its content, not its path
static float value(int part, int param) { Files p("Workspace"); int t, c; static float v[256]; static bool set[256]; return p.read(part, t, v, set, c) && param < c && set[param] ? v[param] : -1; }
static bool record() { Files p("Workspace"); return project_sounds::record(fs, kRecord, p, workBytes); }
static void testIdentity(int kind)
{
    constexpr char kGrowl[] = "Crafty/Wavetables/Basses/Growl.wav"; static project_sounds::Result* const r = shared<project_sounds::Result>(4096); uint64_t want[2], got[2]; Card* a = newCard(kind); fillSource(a);
    const auto play = [&](Card* c, const char* dir) { start(c, [&, dir] { *r = sounds(dir); CHECK(record(), "record"); CHECK(!project_sounds::isPending(), "pending"); }); memcpy(got, out->sound, sizeof got); };
    play(a, kJungle); memcpy(want, got, sizeof want); start(a, [&] { openProject(kJungle); saveProject(kJungle); });
    for (int how = 0; how < 6; how++)
    {
        Card* c = copyOf(a);
        start(c, [&] {
            const Bytes was = Files::get(kGrowl); put("keep.wav", was); Bytes b = was;
            if (how == 0) b = wave(40); // the same length, other sound
            if (how == 1) { uint32_t x, y, m, n; crafty_banks::fileMark(fs, kGrowl, x, m); for (size_t i = 600; i < 1000; i++) b[i] ^= 0x10; put(kGrowl, b); crafty_banks::fileMark(fs, kGrowl, y, n); CHECK(x == y && m == n, "the test's change is not between the blocks that the mark reads"); }
            if (how == 2) b = wave(40, 7);
            if (how == 3) b = noise(3000, 3); // no WAV at all
            if (how < 4) put(kGrowl, b); else f_unlink(kGrowl);
            if (how == 5) put("Crafty/Wavetables/Elsewhere/Growl.wav", wave(41));
        });
        play(c, kJungle); CHECK(r->lost == 1, "%d: lost %d moved %d", how, r->lost, r->moved); CHECK(got[0] != want[0] && got[1] == want[1], "%d: the original can't play, or the other part changed", how); const uint64_t instead = got[0];
        start(c, [&] { CHECK(how >= 4 || value(0, kTable1) == 0, "%d: another file plays: %f", how, value(0, kTable1)); });
        // saved again and again, opened, saved under another name, backed up, checked: it is never taken for the original
        for (int k = 0; k < 2; k++) start(c, [&] { CHECK(openProject(kJungle).lost == 1, "%d: not told", how); saveProject(kJungle); saveProject("Projects/As"); *r = again(); CHECK(r->lost == 1, "%d: not told after a start", how); CHECK(record(), "record"); });
        play(c, "Projects/As"); CHECK(got[0] == instead && r->lost == 1, "%d: saved under another name", how);
        start(c, [&] { CHECK(run(Op::kCheck, kJungle) == State::kDone && strstr(out->second, "1 missing"), "%d: %s | %s", how, out->first, out->second); CHECK((readText(out->report).find("another file now") != std::string::npos) == (how < 4), "%d: %s", how, readText(out->report).c_str()); CHECK(run(Op::kCollect, kJungle) == State::kDone && strstr(out->second, "1 missing"), "%d: %s", how, out->second); CHECK(!fs->exists("Project Archives/Jungle One/Assets/Crafty/Wavetables/Basses/Growl.wav"), "%d: the other file is in the archive", how); CHECK(run(Op::kBackup, kJungle) == State::kDone && strstr(out->second, "1 missing"), "%d: backup %s", how, out->second); });
        // an archive without it, on a card that has it, and one that has another
        for (int k = 0; k < 2; k++) { Card* b = newCard(kind); start(b, [&] { put(k ? kGrowl : "Crafty/Wavetables/Here/Growl.wav", k ? wave(44) : wave(2)); }); carry(c, b, kArchive); start(b, [&] { CHECK(run(Op::kRestore, kArchive) == State::kDone, "%s", out->first); }); play(b, kJungle); CHECK((got[0] == want[0]) == (k == 0) && got[1] == want[1] && r->lost == k, "%d %d: restored without the file: lost %d", how, k, r->lost); freeCard(b); }
        // it comes back: at its place, and for half of them somewhere else. Nothing has to be done
        start(c, [&] { const Bytes was = Files::get("keep.wav"); if (how % 2) put("Crafty/Wavetables/Back/Growl.wav", was); else put(kGrowl, was); });
        for (const char* n : { kJungle, "Projects/As" }) { play(c, n); CHECK(got[0] == want[0] && got[1] == want[1] && r->lost == 0, "%d: %s: the file is back and it sounds different, lost %d", how, n, r->lost); }
        start(c, [&] { openProject("Projects/As"); saveProject("Projects/As"); }); play(c, "Projects/As"); CHECK(got[0] == want[0] && r->lost == 0, "%d: saved after it came back", how); freeCard(c);
    }
    { // the player takes the new file on purpose: that is the project's then
        Card* c = copyOf(a); start(c, [&] { put(kGrowl, wave(40)); wait(); openProject(kJungle); CHECK(record(), "record"); Files p("Workspace"); p.write(0, kTable1, float(twisted_tables::idOf("Basses/Growl.wav"))); saveProject(kJungle); }); play(c, kJungle); CHECK(r->lost == 0 && value(0, kTable1) != 0, "chosen by hand, lost %d", r->lost); const uint64_t mine = got[0]; play(c, kJungle); CHECK(got[0] == mine && mine != want[0], "chosen by hand"); freeCard(c); }
    { // the same by Relink Missing
        Card* c = copyOf(a); start(c, [&] { put(kGrowl, wave(40)); wait(); CHECK(run(Op::kRelink, kJungle) == State::kDone && strstr(out->first, "1 relinked, 0 still"), "%s", out->first); CHECK(strstr(out->ask2, "Growl"), "%s", out->ask2); }); play(c, kJungle); CHECK(r->lost == 0 && got[0] != want[0], "relinked, lost %d", r->lost); freeCard(c); }
    { // the file changes while the project is open
        Card* c = copyOf(a); start(c, [&] { openProject(kJungle); CHECK(record(), "record"); put(kGrowl, wave(40)); CHECK(record(), "record"); saveProject(kJungle); twisted_tables::rescanNow(); wait(); Files p("Workspace"); *r = project_sounds::put(fs, kRecord, p, workBytes, false, false); CHECK(r->lost == 1 && value(0, kTable1) == 0, "lost %d", r->lost); CHECK(record(), "record"); put(kGrowl, wave(2)); twisted_tables::rescanNow(); wait(); *r = project_sounds::put(fs, kRecord, p, workBytes, false, false); CHECK(r->lost == 0 && value(0, kTable1) > 0, "back: lost %d", r->lost); }); play(c, kJungle); CHECK(got[0] == want[0], "changed while it was open"); freeCard(c); }
    // No place for its preset, bank and voice: stand-ins. They are saved, a place gets free, and all are back
    Card* full = newCard(kind); start(full, [&] { Bytes u = userFile(0, 0, 1); for (int i = 0; i < (int)CR_NUSER; i++) { cr_patch_t p; (void)cr_preset_get(nullptr, i % 64, &p); snprintf(p.name, sizeof p.name, "F%d", i); memcpy(&u[CR_FL_PRESETS + i * CR_PATCH_BYTES], &p, sizeof p); } for (int i = 0; i < (int)CR_NUBANK; i++) memcpy(&u[CR_FL_BANKS + i * CR_SECTOR], &userFile(0, 0, 5 + i)[CR_FL_BANKS], CR_SECTOR); put("Crafty/Crafty Synth.user", u); put(kGrowl, wave(2)); put("DX7/x.syx", dxBank(9)); }); carry(a, full, kJungle);
    play(full, kJungle); CHECK(r->lost == 2 && r->kept == 1, "full: lost %d kept %d", r->lost, r->kept); CHECK(got[0] != want[0] && got[1] == want[1], "full"); start(full, [&] { CHECK(value(0, 0) == 0 && value(0, CR_W2BANK + 1) == 1, "stand-ins %f %f", value(0, 0), value(0, CR_W2BANK + 1)); });
    for (int k = 0; k < 2; k++) start(full, [&] { CHECK(openProject(kJungle).lost == 2, "not told"); saveProject(kJungle); saveProject("Projects/As"); });
    start(full, [&] { f_unlink("Crafty/Crafty Synth.user"); }); for (const char* n : { kJungle, "Projects/As" }) { play(full, n); CHECK(r->lost == 0 && got[0] == want[0] && got[1] == want[1], "%s: there is room again: lost %d", n, r->lost); }
    // The power goes between the patch and the record, in either order
    for (int how = 0; how < 2; how++) { Card* c = copyOf(a); start(c, [&] { put(kGrowl, wave(40)); wait(); openProject(kJungle); const Bytes patch = Files::get("Workspace/0.patch"); CHECK(record(), "record"); if (how == 0) { const Bytes p = Files::get(std::string(kJungle) + "/0.patch"); put("Workspace/0.patch", p); CHECK(p != patch, "patch"); } }); start(c, [&] { *r = again(); CHECK(r->lost == 1 && value(0, kTable1) == 0, "%d: lost %d", how, r->lost); CHECK(record(), "record"); put(kGrowl, wave(2)); twisted_tables::rescanNow(); wait(); *r = again(); CHECK(r->lost == 0, "lost"); for (int i = 0; i < 2; i++) out->sound[i] = sound(std::string("Workspace/") + char('0' + i) + ".patch"); }); CHECK(out->sound[0] == want[0], "%d: after a power cut the original is not known any more", how); freeCard(c); }
    freeCard(full); freeCard(a);
}

// The record file: at every moment there is a whole one, and a damaged one is not written over
static project_sounds::Health health(const char* file) { char from[300]; return project_sounds::best(fs, file, from, sizeof from); }
static void testRecord(int kind, bool all)
{
    using project_sounds::Health; static const std::string mine = std::string(kJungle) + "/patterns/twistedSounds"; static project_sounds::Result* const r = shared<project_sounds::Result>(4096); uint64_t want[2], got[2]; Card* a = newCard(kind); fillSource(a);
    const auto play = [&](Card* c, const char* dir) { start(c, [&, dir] { *r = sounds(dir); }); memcpy(got, out->sound, sizeof got); };
    play(a, kJungle); memcpy(want, got, sizeof want); start(a, [&] { CHECK(health(mine.c_str()) == Health::kNone && health(kRecord) == Health::kNone, "a project of older firmware"); openProject(kJungle); saveProject(kJungle); CHECK(health(mine.c_str()) == Health::kGood && fs->exists((mine + ".bak").c_str()) && !fs->exists((mine + ".new").c_str()), "two records"); });
    static const int kOther = twisted_dx::factory() + 40; const auto edit = [] { openProject(kJungle); record(); Files p("Workspace"); p.write(1, 0, float(kOther)); };
    // Cut and failing card at every write, while a changed record replaces one, and while the project is saved
    for (int job = 0; job < 3; job++)
    {
        Card* ready = copyOf(a); start(ready, [&] { if (job == 1) { openProject(kJungle); record(); return; } edit(); if (job == 2) record(); }); Card* c = copyOf(ready);
        const auto work = [&] { if (job == 1) openProject("Projects/Two Parts"); else if (job == 2) project_sounds::copy(fs, kRecord, mine.c_str(), false); else record(); }; const char* const file = job == 2 ? mine.c_str() : kRecord; start(c, work); const long sectors = out->sectors; freeCard(c); int cuts = 0;
        for (long k = 0; k < sectors; k += all ? 1 : sectors / 60 + 1) for (int how = 0; how < 3; how++) // power; one write refused; all from there
        {
            if (how && k > 60 && !all) continue;
            c = copyOf(ready); cuts++; start(c, [&] { if (how) { failIn = k; failFor = how == 1 ? 1 : 1000000; } work(); if (how) { failIn = -1; fs->openFiles = 0; } }, how ? -1 : k);
            start(c, [&] { const Health h = health(file); CHECK(h == Health::kGood || job == 1, "job %d, %s at %ld: the record is %s", job, how ? "card error" : "cut", k, h == Health::kNone ? "gone" : "damaged");
                if (job == 1) { for (const char* p : { "Projects/Two Parts", kJungle }) { *r = openProject(p); CHECK(health(kRecord) == (p == kJungle ? Health::kGood : Health::kNone) && r->lost == 0 && !r->damaged, "opened again at %ld: %s", k, p); } for (int i = 0; i < 2; i++) CHECK(sound(std::string("Workspace/") + char('0' + i) + ".patch") == want[i], "opened again at %ld", k); return; } char from[300]; (void)project_sounds::best(fs, file, from, sizeof from); static project_sounds::Entry e[project_sounds::kMost]; CHECK(project_sounds::load(fs, from, e, project_sounds::kMost) == 4, "entries");
                if (job == 0) { CHECK(record(), "the next one"); CHECK(health(kRecord) == Health::kGood && !fs->exists("Workspace/patterns/twistedSounds.new"), "the next one"); *r = again(); CHECK(r->lost == 0, "lost %d", r->lost); } });
            if (job == 2) { play(c, kJungle); CHECK(got[0] == want[0] && got[1] == want[1], "job 2, %d at %ld: the saved project sounds different", how, k); }
            freeCard(c);
        }
        printf("  %d cuts and card errors, %s\n", cuts, job == 0 ? "a changed record" : job == 1 ? "another project is opened" : "the project is saved"); freeCard(ready);
    }
    { // a full card
        Card* tiny = newCard(kind, 40 * 2048); carry(a, tiny, kJungle); carry(a, tiny, "Crafty"); carry(a, tiny, "DX7"); start(tiny, [&] { edit(); for (int i = 0; put("f" + std::to_string(i), Bytes(1 << 20, 7)); i++) {} for (int i = 0; put("g" + std::to_string(i), Bytes(512, 7)); i++) {} const Bytes was = Files::get(kRecord); CHECK(!record(), "a full card, and it is written"); CHECK(was == Files::get(kRecord) && health(kRecord) == Health::kGood, "full card: the one before is gone"); CHECK(!project_sounds::copy(fs, kRecord, (std::string("Projects/New") + "").c_str(), false), "copy"); }); freeCard(tiny); }
    // one of the two is damaged or gone: the other one counts, and is there twice again
    for (int how = 0; how < 4; how++) { Card* c = copyOf(a); start(c, [&] { const std::string f = how % 2 ? mine + ".bak" : mine; Bytes b = Files::get(f); if (how < 2) { b[700] ^= 4; put(f, b); } else f_unlink(f.c_str()); CHECK(health(mine.c_str()) == Health::kGood, "%d", how); }); play(c, kJungle); CHECK(got[0] == want[0] && got[1] == want[1] && !r->damaged, "one of two, %d", how); start(c, [&] { openProject(kJungle); saveProject(kJungle); CHECK(Files::get(mine) == Files::get(mine + ".bak") && Files::get(mine).size() > 1000, "%d: not twice again", how); }); freeCard(c); }
    // both: that is not a project without a record
    Card* bad = copyOf(a); start(bad, [&] { for (const char* e : { "", ".bak" }) { Bytes b = Files::get(mine + e); b[700] ^= 4; put(mine + e, b); } Files::get(mine); put("DX7/aaa.syx", dxBank(4)); }); // and the places are others' by now
    start(bad, [&] {
        const Tree was = tree(kJungle); CHECK(health(mine.c_str()) == Health::kDamaged, "not noticed"); for (int k = 0; k < 2; k++) { *r = openProject(kJungle); CHECK(r->damaged && r->lost == 0, "not told"); CHECK(record(), "record"); CHECK(health(kRecord) == Health::kDamaged, "a new record over a damaged one"); saveProject(kJungle); *r = again(); CHECK(r->damaged, "after a start"); }
        sameBut(was, tree(kJungle), {}, "the damaged record"); saveProject("Projects/As"); CHECK(health("Projects/As/patterns/twistedSounds") == Health::kDamaged, "under another name it looks whole");
        openProject("Projects/Two Parts"); CHECK(record() && health(kRecord) == Health::kGood, "the next project");
        CHECK(run(Op::kCheck, kJungle) == State::kDone && strstr(out->second, "1 damaged"), "%s | %s", out->first, out->second); CHECK(run(Op::kCollect, kJungle) == State::kDone && strstr(out->second, "1 damaged"), "%s", out->second); CHECK(run(Op::kRestore, kArchive) == State::kDone, "%s", out->first); CHECK(health("Projects/Jungle One_1/patterns/twistedSounds") == Health::kDamaged, "restored it looks whole"); sameBut(was, tree(kJungle), {}, "the damaged record");
        CHECK(run(Op::kRelink, kJungle, false) == State::kIdle && strstr(out->ask1, "damaged"), "%s", out->ask1); sameBut(was, tree(kJungle), {}, "answered with no");
    });
    start(bad, [&] { f_unlink("DX7/aaa.syx"); wait(); CHECK(run(Op::kRelink, kJungle) == State::kDone && strstr(out->first, "record is new"), "%s | %s", out->first, out->second); CHECK(health(mine.c_str()) == Health::kGood, "repaired"); }); play(bad, kJungle); CHECK(got[0] == want[0] && got[1] == want[1] && !r->damaged, "repaired"); freeCard(bad); freeCard(a);
}
// TG-168, 169, 173, 174: a project's backups. Every file once, however many backups there are
static void testBackup(int kind, bool all)
{
    constexpr char kPool[] = "Project Backups/Jungle One"; Card* a = newCard(kind); fillSource(a, true); uint64_t want[2]; start(a, [&] { sounds(kJungle); }); memcpy(want, out->sound, sizeof want);
    start(a, [&] { openProject(kJungle); saveProject(kJungle); }); Card* before = copyOf(a);
    start(a, [&] {
        const Tree was = tree("Projects"); CHECK(run(Op::kBackup, kJungle) == State::kDone && strstr(out->first, "Backup 1 of Jungle One"), "%s | %s", out->first, out->second); const int files = filesIn((std::string(kPool) + "/Files").c_str()); CHECK(files > 8, "%d", files); CHECK(!out->asked, "asked");
        CHECK(run(Op::kBackup, kJungle) == State::kDone && strstr(out->first, "has not changed"), "%s | %s", out->first, out->second); CHECK(!fs->exists("Project Backups/Jungle One/0002.txt") && !fs->exists("Project Backups/Jungle One/~LIST.TMP"), "an empty backup");
        Bytes pat = Files::get("Projects/Jungle One/patterns/pattern_12.mtp"); pat[300] ^= 1; put("Projects/Jungle One/patterns/pattern_12.mtp", pat); put("Projects/Jungle One/patterns/pattern_30.mtp", pat); f_unlink("Projects/Jungle One/instruments/1 Kick.pti");
        CHECK(run(Op::kBackup, kJungle) == State::kDone && strstr(out->first, "Backup 2") && strstr(out->second, "1 new file"), "%s | %s", out->first, out->second); CHECK(filesIn((std::string(kPool) + "/Files").c_str()) == files + 1, "files");
        for (int v = 1; v <= 2; v++) CHECK(run(Op::kVerify, (std::string(kPool) + "/000" + char('0' + v) + ".txt").c_str()) == State::kDone && strstr(out->first, "is whole"), "%d: %s", v, out->first);
        CHECK(run(Op::kRestore, kPool) == State::kDone && strstr(out->ask1, "backup 2") && strstr(out->second, "Complete"), "%s | %s | %s", out->ask1, out->first, out->second); sameBut(below(kJungle, true), below("Projects/Jungle One_1", true), { "project.mt", "0.patch", "1.patch" }, "the last backup");
        CHECK(run(Op::kRestore, "Project Backups/Jungle One/0001.txt") == State::kDone && strstr(out->ask1, "backup 1"), "%s | %s", out->ask1, out->first); Tree old; for (auto& [n, v] : was) if (n.rfind(std::string(kJungle) + "/", 0) == 0) old[n.substr(strlen(kJungle) + 1)] = v; old.erase("instruments/._1 Kick.pti"); old.erase("patterns/twistedSounds"); old.erase("patterns/twistedSounds.bak"); sameBut(old, below("Projects/Jungle One_2", true), { "project.mt", "0.patch", "1.patch" }, "the first backup");
    });
    start(a, [&] { sounds("Projects/Jungle One_2"); }); CHECK(out->sound[0] == want[0] && out->sound[1] == want[1], "the first backup sounds different");
    // on a card that has nothing, and one where everything is something else
    for (int how = 0; how < 2; how++) { Card* b = newCard(kind); if (how) start(b, [&] { put("DX7/a.syx", dxBank(9)); put("DX7/b.syx", dxBank(8)); put("Crafty/Wavetables/Basses/Growl.wav", wave(9)); put("Crafty/Wavetables/A.wav", wave(12)); wait(); }); carry(a, b, kPool); start(b, [&] { CHECK(run(Op::kRestore, "Project Backups/Jungle One/0001.txt") == State::kDone && strstr(out->second, "Complete"), "%s | %s", out->first, out->second); }); start(b, [&] { sounds("Projects/Jungle One"); }); CHECK(out->sound[0] == want[0] && out->sound[1] == want[1], "a backup on another card sounds different (%d)", how); freeCard(b); }
    start(a, [&] { // damage
        const Tree good = tree(kPool); const Tree was = tree("Projects"); for (auto& [n, v] : good) { if (n.find("0002.txt") != std::string::npos) continue; Bytes bad = v; bad[bad.size() / 2] ^= 8; put(n, bad); const bool used = readText("Project Backups/Jungle One/0001.txt").find(n.substr(n.rfind('/') + 1, 8)) != std::string::npos || n.find("0001.txt") != std::string::npos; if (used) CHECK(run(Op::kRestore, "Project Backups/Jungle One/0001.txt") == State::kError, "%s is damaged and was restored", n.c_str()); put(n, v); } CHECK(was == tree("Projects"), "a damaged backup has changed something");
    });
    // all projects at once: the damaged ones too, each as it is; a second time nothing is written
    start(a, [&] { CHECK(run(Op::kBackupAll, "Projects") == State::kDone && strstr(out->first, "7 projects backed up"), "%s | %s", out->first, out->second); CHECK(out->asked, "not asked"); CHECK(fs->exists("Project Backups/Sub~Plain/0001.txt") && fs->exists("Project Backups/Gone/0001.txt") && fs->exists("Project Backups/Damaged/0001.txt"), "one is missing:\n%s", readText(out->report).c_str()); const Tree was = tree("Project Backups"); CHECK(run(Op::kBackupAll, "Projects") == State::kDone, "%s", out->first); CHECK(was == tree("Project Backups"), "written again");
        CHECK(run(Op::kCollectAll, "Projects") == State::kDone && strstr(out->first, "7 projects collected"), "%s | %s", out->first, out->second); CHECK(fs->exists("Project Archives/Two Parts/archive.txt") && fs->exists("Project Archives/Plain/archive.txt"), "archives"); CHECK(run(Op::kBackupAll, "Projects", false) == State::kIdle, "no"); });
    // power cuts: the backups before stay whole, the next one succeeds
    start(before, [&] { CHECK(run(Op::kBackup, kJungle) == State::kDone, "%s", out->first); Bytes pat = Files::get("Projects/Jungle One/patterns/pattern_12.mtp"); pat[300] ^= 1; put("Projects/Jungle One/patterns/pattern_12.mtp", pat); put("Projects/Jungle One/instruments/9 New.pti", instrument(9000, false, 77)); }); Card* c = copyOf(before); start(c, [&] { run(Op::kBackup, kJungle); }); const long sectors = out->sectors; freeCard(c); int cuts = 0;
    for (long k = 0; k < sectors; k += all ? 1 : sectors / 45 + 1) { c = copyOf(before); cuts++; start(c, [&] { run(Op::kBackup, kJungle); }, k); start(c, [&] { CHECK(run(Op::kVerify, "Project Backups/Jungle One/0001.txt") == State::kDone, "cut at %ld: the first: %s", k, out->first); CHECK(run(Op::kBackup, kJungle) == State::kDone, "cut at %ld: %s %s", k, out->first, out->second); CHECK(!fs->exists("Project Backups/Jungle One/~LIST.TMP") && !fs->exists("Project Backups/Jungle One/Files/~COPYING.TMP"), "cut at %ld: left", k); CHECK(run(Op::kVerify, "Project Backups/Jungle One/0002.txt") == State::kDone && !fs->exists("Project Backups/Jungle One/0003.txt"), "cut at %ld: the second: %s", k, out->first); }); freeCard(c); }
    printf("  %d power cuts of a backup\n", cuts);
    { // a copy made by hand has the name: left alone, and the backup has a place of its own
        Card* hand = newCard(kind); fillSource(hand, true); start(hand, [&] { const Tree t = tree("Projects/Two Parts"); f_mkdir("Project Backups"); f_mkdir("Project Backups/Two Parts"); for (auto& [n, v] : t) { const std::string to = "Project Backups" + n.substr(8); for (size_t at = to.find('/', 26); at != std::string::npos; at = to.find('/', at + 1)) f_mkdir(to.substr(0, at).c_str()); put(to, v); }
            const Tree was = tree("Project Backups/Two Parts"); CHECK(run(Op::kBackup, "Projects/Two Parts") == State::kDone && strstr(out->first, "Backup 1 of Two Parts"), "%s | %s", out->first, out->second); CHECK(was.size() > 3 && tree("Project Backups/Two Parts") == was && fs->exists("Project Backups/Two Parts~/0001.txt"), "the copy made by hand"); CHECK(run(Op::kBackup, "Projects/Two Parts") == State::kDone && strstr(out->first, "has not changed"), "%s", out->first);
            CHECK(run(Op::kRestore, "Project Backups/Two Parts~") == State::kDone && fs->exists("Projects/Two Parts_1/project.mt"), "%s | %s", out->first, out->second); }); freeCard(hand); }
    { Card* tiny = newCard(kind, 40 * 2048); start(tiny, [&] { basics("Projects/P"); for (int i = 0; put("f" + std::to_string(i), Bytes(1 << 20, 7)); i++) {} for (int i = 0; put("g" + std::to_string(i), Bytes(50000, 7)); i++) {} CHECK(run(Op::kBackup, "Projects/P") == State::kError, "a full card: %s", out->first); CHECK(!fs->exists("Project Backups/P/0001.txt"), "half a backup"); }); freeCard(tiny); }
    freeCard(before); freeCard(a);
}
static void testOld(int kind) // .mti with WAVs, format 12, no patches; many files
{
    Card* a = newCard(kind); start(a, [&] {
        Bytes i = instrument(500, false, 3); i.resize(392); i[8] = i[9] = i[10] = i[11] = 7; i[12] = 368 & 255; put("Projects/Old/project.mt", projectFile(12)); Bytes p = projectFile(12); p.resize(1572); p[12] = 1572 & 255; p[13] = 1572 >> 8; put("Projects/Old/project.mt", p);
        put("Projects/Old/instruments/instrument_01.mti", i); put("Projects/Old/instruments/instrument_02.mti", i); put("Projects/Old/samples/instr01.wav", wave(3)); 
        CHECK(run(Op::kCheck, "Projects/Old") == State::kDone && strstr(out->second, "1 damaged"), "%s | %s\n%s", out->first, out->second, readText(out->report).c_str()); put("Projects/Old/samples/instr02.wav", wave(4)); CHECK(run(Op::kCheck, "Projects/Old") == State::kDone && strstr(out->first, "complete"), "%s\n%s", out->second, readText(out->report).c_str());
        for (int k = 0; k < 300; k++) put("Projects/Old/deep/er/" + std::to_string(k) + ".txt", noise(20 + k, k)); CHECK(run(Op::kCollect, "Projects/Old") == State::kDone, "%s %s", out->first, out->second); CHECK(run(Op::kRestore, "Project Archives/Old") == State::kDone, "%s %s", out->first, out->second); sameBut(below("Projects/Old"), below("Projects/Old_1"), {}, "old");
        CHECK(run(Op::kCollect, "Project Archives/Old") == State::kDone, "an archive of an archive: %s", out->first);
    });
    freeCard(a);
}

// TG-176: run_archive_tests.py makes and reads the other side's ZIPs
static Bytes fromHost(const std::string& p) { std::ifstream f(p, std::ios::binary); return Bytes(std::istreambuf_iterator<char>(f), {}); }
static void zipOut(const char* dir)
{
    Card* a = newCard(FM_FAT32); fillSource(a, true);
    start(a, [&] {
        constexpr char kFolder[] = "Project Archives/Jungle One", kZip[] = "Project Archives/Jungle One.zip"; CHECK(run(Op::kCollect, kJungle) == State::kDone, "%s", out->first); const Tree was = tree(kFolder);
        CHECK(run(Op::kZip, kFolder, false) == State::kIdle && strstr(out->ask1, "Make a ZIP file of") && !fs->exists(kZip), "%s", out->ask1); CHECK(run(Op::kZip, kFolder) == State::kDone && strstr(out->first, "Jungle One.zip"), "%s | %s", out->first, out->second); CHECK(tree(kFolder) == was, "the folder changed");
        const Bytes b = Files::get(kZip); std::ofstream(std::string(dir) + "/own.zip", std::ios::binary).write((const char*)b.data(), b.size());
        CHECK(run(Op::kTestZip, kZip) == State::kDone && strstr(out->first, "is whole") && strstr(out->second, "archive"), "%s | %s", out->first, out->second);
        CHECK(run(Op::kZip, kFolder) == State::kDone && fs->exists("Project Archives/Jungle One_1.zip"), "a second one: %s", out->first);
        CHECK(run(Op::kZip, kJungle) == State::kError && run(Op::kUnzip, kFolder) == State::kError, "not what it is for");
        CHECK(run(Op::kUnzip, kZip) == State::kDone && strstr(out->first, "Project Archives/Jungle One_"), "%s | %s", out->first, out->second); CHECK(run(Op::kVerify, "Project Archives/Jungle One_1") == State::kDone, "%s", out->first);
        Bytes d = Files::get((std::string(kFolder) + "/project.mt").c_str()); d[300] ^= 1; put(std::string(kFolder) + "/project.mt", d); const Tree before = tree("Project Archives"); CHECK(run(Op::kZip, kFolder) == State::kError && strstr(out->first, "damaged") && tree("Project Archives") == before, "a damaged archive: %s", out->first);
    });
    freeCard(a);
}
static void zipIn(const char* dir, bool all)
{
    Card* a = newCard(FM_FAT32); fillSource(a, true); static uint64_t* const want = shared<uint64_t>(64);
    start(a, [&] { sounds(kJungle); }); want[0] = out->sound[0]; want[1] = out->sound[1]; freeCard(a);
    int damaged = 0, same = 0, files = 0; static int* const how = shared<int>(64);
    std::vector<std::string> names; for (auto& e : std::filesystem::directory_iterator(dir)) if (e.path().extension() == ".zip") names.push_back(e.path().filename().string());
    std::sort(names.begin(), names.end());
    static Tree right; // of own.zip, unpacked
    for (const int kind : { FM_FAT32, FM_EXFAT })
    {
        Card* empty = newCard(kind);
        for (const std::string& n : names)
        {
            if (kind == FM_EXFAT && n.rfind("any_", 0) == 0) continue;
            files++; Card* c = copyOf(empty); const std::string path = "From Mac/" + n; how[0] = 0;
            start(c, [&] {
                put(path, fromHost(std::string(dir) + "/" + n)); const State s = run(Op::kUnzip, path.c_str()); const bool good = n.rfind("good_", 0) == 0 || n == "own.zip";
                const std::string first = out->first, second = out->second;
                if (good) { CHECK(s == State::kDone, "%s: %s | %s", n.c_str(), first.c_str(), second.c_str()); }
                else if (n == "plain.zip") { CHECK(s == State::kDone && fs->exists("Projects/My Tune/project.mt") && pathIn("Projects/My Tune") == "Projects/My Tune", "%s: %s", n.c_str(), first.c_str()); CHECK(run(Op::kCheck, "Projects/My Tune") == State::kDone, "%s", out->first); return; }
                else if (n.rfind("bad_", 0) == 0) CHECK(s == State::kError && !first.empty(), "%s was unpacked", n.c_str());
                if (s == State::kError) { CHECK(tree("").size() == 1 || !fs->exists("Project Archives") || tree("Project Archives").empty(), "%s left something", n.c_str()); how[0] = 1; return; }
                const std::string archive = first.substr(10); const Tree t = tree(archive.c_str());
                if (n == "good_big.zip") CHECK(Files::get((archive + "/big.bin").c_str()) == fromHost(std::string(dir) + "/big.bin"), "the big one differs");
                CHECK(run(Op::kVerify, archive.c_str()) == State::kDone, "%s: %s", n.c_str(), out->first); if (!good) { how[0] = 2; return; }
                CHECK(run(Op::kRestore, archive.c_str()) == State::kDone && strstr(out->second, "Complete"), "%s: %s | %s", n.c_str(), out->first, out->second); });
            damaged += how[0] == 1; same += how[0] == 2;
            if (n.rfind("good_", 0) == 0 || n == "own.zip") { start(c, [&] { sounds("Projects/Jungle One"); }); CHECK(out->sound[0] == want[0] && out->sound[1] == want[1], "%s: another sound", n.c_str()); }
            freeCard(c);
        }
        freeCard(empty);
    }
    (void)right;
    // power cuts, and a card that is full
    int cuts = 0;
    for (const bool packs : { true, false })
    {
        Card* c = newCard(FM_FAT32); start(c, [&] { put("x.zip", fromHost(std::string(dir) + "/good_best.zip")); if (packs) run(Op::kUnzip, "x.zip"); });
        const char* const what = packs ? "Project Archives/Jungle One" : "x.zip"; const Op op = packs ? Op::kZip : Op::kUnzip; Card* d = copyOf(c); start(d, [&] { CHECK(run(op, what) == State::kDone, "%s", out->first); }); const long most = out->sectors; freeCard(d);
        for (long k = 0; k < most; k += all ? 1 : most / 60 + 1)
        {
            d = copyOf(c); cuts++; start(d, [&] { run(op, what); }, k); start(d, [&] { const char* const made = packs ? "Project Archives/Jungle One.zip" : "Project Archives/Jungle One";
                if (fs->exists(made)) CHECK(run(packs ? Op::kTestZip : Op::kVerify, made) == State::kDone, "cut %ld: half of it: %s", k, out->first); if (fs->exists("Project Archives")) for (auto& [n, v] : tree("Project Archives")) CHECK(n.find(".TMP") == std::string::npos, "cut %ld left %s", k, n.c_str()); CHECK(run(op, what) == State::kDone, "cut %ld, again: %s", k, out->first); }); freeCard(d);
        }
        freeCard(c);
    }
    { Card* tiny = newCard(FM_FAT32, 40 * 2048); start(tiny, [&] { put("x.zip", fromHost(std::string(dir) + "/good_best.zip")); for (int i = 0; put("f" + std::to_string(i), Bytes(1 << 20, 7)); i++) {} for (int i = 0; put("g" + std::to_string(i), Bytes(50000, 7)); i++) {} CHECK(run(Op::kUnzip, "x.zip") == State::kError && !fs->exists("Project Archives/Jungle One"), "a full card: %s", out->first); }); freeCard(tiny); }
    printf("  %d ZIP files: %d refused, %d with a harmless change; %d power cuts\n", files, damaged, same, cuts);
}

// TG-119: a synth's sound that was frozen: its wavetables go along, though no part of the project plays them any more
static void testFrozen(int kind)
{
    Card* a = newCard(kind); fillSource(a); uint64_t want[2]; start(a, [&] { sounds(kJungle); }); memcpy(want, out->sound, sizeof want);
    start(a, [&] { // as finishFreeze() keeps it; then other sounds are chosen
        openProject(kJungle); saveProject(kJungle); const std::string p = std::string(kJungle) + "/patterns/frozen_3"; put(p + "_1.patch", Files::get("Workspace/0.patch")); put(p + "_2.patch", Files::get("Workspace/1.patch")); CHECK(project_sounds::copy(fs, kRecord, (p + ".sounds").c_str(), false), "kept");
        put("Workspace/0.patch", patch(kCrafty, CR_NP + 3, {})); put("Workspace/1.patch", patch(kAcd, 20, { { 1, 0.5f } })); saveProject(kJungle);
        CHECK(run(Op::kCheck, kJungle) == State::kDone && strstr(out->first, "complete"), "%s | %s", out->first, out->second); CHECK(readText(out->report).find("Growl.wav (freeze 3)") != std::string::npos, "not told:\n%s", readText(out->report).c_str());
        CHECK(run(Op::kCollect, kJungle) == State::kDone && strstr(out->second, "Complete"), "%s %s", out->first, out->second); CHECK(fs->exists("Project Archives/Jungle One/Assets/Crafty/Wavetables/Basses/Growl.wav"), "its wavetable is not in the archive"); CHECK(run(Op::kVerify, kArchive) == State::kDone, "%s", out->first);
    });
    // Unfreeze, Old Sound: as bringSound() does it
    const auto bring = [&](const char* dir) { openProject(dir); const std::string p = std::string(dir) + "/patterns/frozen_3"; put("Workspace/0.patch", Files::get(p + "_1.patch")); put("Workspace/1.patch", Files::get(p + "_2.patch")); put("Workspace/patterns/f", Files::get(p + ".sounds")); project_sounds::forget(); Files w("Workspace"); const auto r = project_sounds::put(fs, "Workspace/patterns/f", w, workBytes); CHECK(r.lost == 0, "lost %d", r.lost); CHECK(project_sounds::record(fs, kRecord, w, workBytes), "record"); saveProject("Projects/Back"); for (int i = 0; i < 2; i++) out->sound[i] = sound(std::string("Workspace/") + char('0' + i) + ".patch"); };
    for (int how = 0; how < 3; how++) // the same card, an empty one, one where every number and place is another thing's
    {
        Card* b = how == 0 ? copyOf(a) : newCard(kind); char* const name = shared<char>(4096); strcpy(name, kJungle);
        if (how == 2) start(b, [&] { put("Crafty/Wavetables/Basses/Growl.wav", wave(9)); put("Crafty/Wavetables/Aaa.wav", wave(11)); put("Crafty/Wavetables/Bbb.wav", wave(12)); put("Crafty/Crafty Synth.user", userFile(6, 9, 2)); put("DX7/aaa.syx", dxBank(4)); put("DX7/bbb.syx", dxBank(5)); wait(); });
        if (how > 0) { carry(a, b, kArchive); start(b, [&] { CHECK(run(Op::kRestore, kArchive) == State::kDone && strstr(out->second, "Complete"), "%d: %s | %s", how, out->first, out->second); strcpy(name, strstr(out->first, "Projects/")); CHECK(run(Op::kCheck, name) == State::kDone && strstr(out->first, "complete"), "%d: %s | %s", how, out->first, out->second); }); }
        start(b, [&] { bring(name); }); CHECK(out->sound[0] == want[0] && out->sound[1] == want[1], "%d: another sound after Unfreeze", how); start(b, [&] { sounds("Projects/Back"); }); CHECK(out->sound[0] == want[0] && out->sound[1] == want[1], "%d: another sound after saving", how); munmap(name, 4096); freeCard(b);
    }
    // another file of the same content is chosen for a lost one: the frozen sound finds it
    { Card* b = copyOf(a); start(b, [&] { f_mkdir("Crafty/Wavetables/Moved"); put("Crafty/Wavetables/Moved/Growl.wav", wave(2)); f_unlink("Crafty/Wavetables/Basses/Growl.wav"); wait(); CHECK(run(Op::kCheck, kJungle) == State::kDone && strstr(out->first, "complete"), "moved: %s | %s", out->first, out->second); bring(kJungle); }); CHECK(out->sound[0] == want[0], "moved: another sound"); freeCard(b);
      b = copyOf(a); start(b, [&] { f_rename("Project Archives/Jungle One", "Project Archives/Old One"); f_unlink("Crafty/Wavetables/Basses/Growl.wav"); wait(); CHECK(run(Op::kRelink, kJungle) == State::kDone && strstr(out->first, "brought back"), "relink: %s | %s", out->first, out->second); }); start(b, [&] { bring(kJungle); }); CHECK(out->sound[0] == want[0], "relinked: another sound"); freeCard(b); }
    // gone, damaged: told, and the archive is made all the same
    start(a, [&] { f_unlink("Crafty/Wavetables/Basses/Growl.wav"); wait(); CHECK(run(Op::kCheck, kJungle) == State::kDone && strstr(out->second, "0 damaged, 1 missing"), "%s | %s", out->first, out->second); CHECK(run(Op::kCollect, kJungle) == State::kDone, "%s | %s", out->first, out->second); Bytes b = Files::get(std::string(kJungle) + "/patterns/frozen_3.sounds"); b[60] ^= 1; for (const char* e : { "", ".bak" }) put(std::string(kJungle) + "/patterns/frozen_3.sounds" + e, b); CHECK(run(Op::kCheck, kJungle) == State::kDone && strstr(out->second, "1 damaged"), "%s | %s", out->first, out->second); });
    freeCard(a);
}

int main(int argc, char** argv)
{
    if (argc > 2 && !strncmp(argv[1], "zip", 3)) { out = shared<Shared>(4096); !strcmp(argv[1], "zipout") ? zipOut(argv[2]) : zipIn(argv[2], argc > 3); printf("zip      %s\n", failures ? "WRONG" : "ok"); return failures != 0; }
    out = shared<Shared>(4096); const bool all = argc > 1 && !strcmp(argv[1], "--all"); const char* only = argc > 1 && !all ? argv[1] : "";
    const auto test = [&](const char* n, const std::function<void()>& f) { if (!*only || !strcmp(only, n)) { const int was = failures; f(); printf("%-8s %s\n", n, failures == was ? "ok" : "WRONG"); fflush(stdout); } };
    for (int kind : { FM_FAT32, FM_EXFAT })
    {
        if (kind == FM_FAT32) printf("FAT32\n"); else printf("exFAT\n");
        test("check", [&] { testCheck(kind); }); for (int how = 0; how < 3; how++) test("round", [&] { testRound(kind, how); });
        test("parts", [&] { testParts(kind); }); test("damage", [&] { testDamage(kind); }); test("relink", [&] { testRelink(kind); }); test("frozen", [&] { testFrozen(kind); }); test("places", [&] { testPlaces(kind); }); test("tidy", [&] { testTidy(kind, all); }); test("automatic", [&] { testAutomatic(kind); }); test("identity", [&] { testIdentity(kind); }); test("record", [&] { testRecord(kind, all); }); test("backup", [&] { testBackup(kind, all); }); test("old", [&] { testOld(kind); }); test("power", [&] { testPower(kind, all); });
    }
    printf("%d checks and starts here, %d failures. The job: %zu bytes on this computer\n", checks, failures, sizeof(ProjectJob)); return failures != 0;
}
