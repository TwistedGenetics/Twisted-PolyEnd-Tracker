// Twisted (TG-119): Freeze and Unfreeze themselves (tFreeze.cpp) with the real PatternStore and PatternTools on a card in memory.
// The synth, the screen and the renderer are stand-ins. What must hold: the notes go only when all that brings them back is on the
// card; the right freeze is found by the sound of its sample; nothing made since is replaced without asking.
#define TRACE_LIB
#include "seq_trace.cpp"
#include "../FileManager/PatternStore.cpp"
#undef snprintf
#include "../interface/patternEditor/tFreeze.cpp"
#include <set>
static int failed = 0;
#define CHECK(name, cond) do { const bool ok_ = (cond); failed += !ok_; printf("%s  %s\n", ok_ ? "ok  " : "FAIL", name); } while (0)
using Bytes = std::vector<uint8_t>;
struct Memory : FileSystem
{
    std::map<std::string, Bytes> files; struct H { std::string n; size_t at; bool write; }; int left = -1, open = 0;
    bool step() { if (left == 0) return false; if (left > 0) left--; return true; }
    bool isSdCardInserted() override { return true; } void setMountEventCallback(CardStateChangeCallback) override {} bool remount() override { return true; }
    bool exists(const char* p) override { return files.count(p); } bool rename(const char* a, const char* b) override { if (!step() || files.count(b)) return false; files[b] = files[a]; files.erase(a); return true; }
    bool mkdir(uint8_t, const char*, bool) override { return true; } bool remove(const char* p) override { return step() && files.erase(p); } bool removeDirWithFiles(const char*) override { return false; } bool removeOnlyDirFiles(const char*) override { return false; }
    bool isSameData(const char*, const char*) override { return false; } bool dropName(const char*) override { return false; } bool getFreeSpace(uint64_t&, uint32_t&) override { return false; }
    size_t getFileSize(const char* p) override { return files[p].size(); } size_t getFileSize(FileHandle h) override { return files[((H*)h)->n].size(); } size_t getFileAvailable(FileHandle) override { return 0; }
    std::tuple<bool, FileHandle> openFile(const char* p, FileOpenMode m, FileHandle*) override { if (m == kRead ? !files.count(p) : !step()) return { false, nullptr }; if (m != kRead) files[p] = {}; open++; return { true, new H{ p, 0, m != kRead } }; }
    int32_t readFile(void* to, size_t n, FileHandle f) override { H& h = *(H*)f; const Bytes& b = files[h.n]; n = std::min(n, b.size() - std::min(h.at, b.size())); if (n) memcpy(to, b.data() + h.at, n); h.at += n; return (int32_t)n; }
    int32_t writeFile(const void* d, size_t n, FileHandle f) override { H& h = *(H*)f; if (!step()) return -1; Bytes& b = files[h.n]; b.insert(b.end(), (const uint8_t*)d, (const uint8_t*)d + n); return (int32_t)n; }
    bool seekFileCur(int, FileHandle) override { return false; } bool seekFile(uint32_t p, FileHandle f) override { ((H*)f)->at = p; return true; } void closeFile(FileHandle f, bool) override { delete (H*)f; open--; } void endFile(FileHandle) override {} bool isFileOpen(FileHandle) override { return true; }
    bool enableFastSeek(FileHandle, uint32_t*, uint32_t, uint32_t*, uint32_t*) override { return false; } bool readSectorsAsync(uint8_t*, uint32_t, uint32_t) override { return false; } bool pollAsyncRead(bool*) override { return true; } bool waitAsyncRead() override { return true; } bool isAsyncReadBusy() override { return false; }
    int createInstrumentsList(const char*, char**, uint8_t, uint32_t*) override { return 0; } int countContainedFiles(const char*) override { return 0; } int createFilesList(const char*, uint16_t, char**, uint16_t, uint16_t, enListFileFilter, uint16_t, uint16_t, enListFileFilter, uint32_t*) override { return 0; }
    void listDirContents(const char*, DirContentType, std::function<bool(const char*)>, char*, int, int, int& n, char**) override { n = 0; } int readNbFiles(const char*) override { return 0; } bool nesDir_open(const char*) override { return false; } bool nesDir_readItem(char*, uint8_t*, uint8_t*, uint32_t*) override { return false; } void nesDir_close() override {}
} sd;
bool BreakLabMemory::copyFile(const char* a, const char* b) { if (!sd.files.count(a)) return !sd.files.count(b) || sd.remove(b); if (!sd.step()) return false; sd.files[b] = sd.files[a]; return true; }
namespace SdPaths { void ensureDir(FileSystem*, const char*) {} }
static Sequencer::strPattern scratchA, scratchB; Sequencer::strPattern* cFileManager::getScratchPattern() { return &scratchA; } Sequencer::strPattern* cFileManager::getSecondScratchPattern() { return &scratchB; }
void cFileManager::setInstrumentStructChanged(uint8_t) {} bool cFileManager::exportSoundRenderSelection(char*) { return true; }
RAW(mtAudioExport, exporter, 1) mtKeyboardManager ModuleBase::keyboardManager; char* mtKeyboardManager::getName() { static char n[8] = "x"; return n; }
strTrackerPattern cPatternEditor::trackerPattern; static strTrackerPattern::strTracks trackerTexts[16]; strTrackerPattern::strTracks (&strTrackerPattern::track)[strTrackerPattern::kTrackCount] = trackerTexts;
static std::string said[2]; void InterfacePopups::show(uint8_t, const char* a, const char* b, uint8_t) { said[0] = a; said[1] = b; if (said[0].size() > 42 || said[1].size() > 46) { printf("FAIL  too long: %s | %s\n", a, b); failed++; } } void cPatternEditor::showKeyboardExport() {}
// The synth: a sound is a number, in the file of its patch
static int plays[3] = { 1, 2, 3 }, typeOf[3] = {}, restored = 0; static bool patchFails = false, tablesFail = false; alignas(64) static char synthRaw[sizeof(Synth)], trackerObject[sizeof(TrackerImpl)];
TrackerImpl* TrackerImpl::getInstance() { return (TrackerImpl*)trackerObject; } Synth& TrackerImpl::getSynth() { return *(Synth*)synthRaw; }
static std::string patchFile(const char* n) { return std::string("Workspace/") + n + ".patch"; }
static bool writeAll(const std::string& p, const Bytes& b) { auto [ok, h] = sd.openFile(p.c_str(), FileSystem::kWriteCreateNew, nullptr); if (!ok) return false; const bool done = sd.writeFile(b.data(), b.size(), h) == (int32_t)b.size(); sd.closeFile(h, true); return done; }
bool Synth::keepFrozen(int p, const char* n) { return !patchFails && writeAll(patchFile(n), { uint8_t(plays[p]), uint8_t(typeOf[p]) }); } bool Synth::isAsFrozen(int p, const char* n) { return sd.files[patchFile(n)] == Bytes{ uint8_t(plays[p]), uint8_t(typeOf[p]) }; }
bool Synth::restoreFrozen(int p, const char* n) { const Bytes b = sd.files[patchFile(n)]; if (b.size() != 2) return false; plays[p] = b[0]; typeOf[p] = b[1]; restored++; return true; }
int Synth::getInstrumentTypeIdx(int p) { return typeOf[p]; } int Synth::getMaxVoiceCount(int) { return 4; } void Synth::setVoiceCount(int, int) {} void Synth::validateSynthPartSettings(int, SynthPartSettings&) {} void Synth::savePatchToWorkspace(int) {}
static int brought = 0; namespace project_sounds_service { bool keep(const char* f) { return !tablesFail && writeAll(f, { 7 }); } void restored(int, const char* f) { brought += sd.files.count(f); } }
void audioEngine::refreshSynthInstrumentParams(SynthPartSettings&, int) {}
using Asks = cPatternEditor::Asks;
static cPatternEditor& ed = patternEditor; static Pattern& now() { return *sequencer.getActualPattern(); }
static bool same(const Pattern& a, const Pattern& b) { return !memcmp(a.track, b.track, sizeof(a.track)); }
static Pattern empty(int steps) { Pattern p; sequencer.clearPattern(&p); Sequencer::setPatternLastStep(&p, uint8_t(steps - 1)); return p; }
static Bytes wav(int n, int seed) { Bytes b(44); memcpy(&b[0], "RIFF", 4); memcpy(&b[8], "WAVEfmt ", 8); b[16] = 16; memcpy(&b[36], "data", 4); const uint32_t s = n; memcpy(&b[40], &s, 4); for (int i = 0; i < n; i++) b.push_back(uint8_t(i * 7 + (i >> 8) * seed)); return b; }
static std::string sampleFile(int i) { char p[64]; snprintf(p, sizeof p, "Workspace/samples/instr%02d.wav", i + 1); return p; }
static void sample(int i, int n, int seed) { sd.files[sampleFile(i)] = wav(n, seed); mtProject.instrument[i].isActive = 1; mtProject.instrument[i].sample.length = n / 2; snprintf(mtProject.instrument[i].sample.file_name, 20, "Selection%d", seed); }
static void select(int t0, int t1, int s0, int s1) { auto& s = ed.trackerPattern; s.selectState = 2; s.selectColumn = 0; s.selectStartTrack = t0; s.selectEndTrack = t1; s.selectStartStep = s0; s.selectEndStep = s1; }
static void cursor(int t, int s) { ed.trackerPattern.selectState = 0; ed.trackerPattern.actualTrack = t; ed.trackerPattern.actualStep = s; }
static void note(int t, int s, int n, int instrument) { now().track[t].step[s].note = int8_t(n); now().track[t].step[s].instrument = uint8_t(instrument); }
static Pattern before;
static void begin() // a synth on track 9, a sample on track 2
{
    sd = Memory(); newFileManager.fileSystem = &sd; memset(&mtProject, 0, sizeof mtProject); mtProject.values.dryMixVolume = 80; for (auto& v : mtProject.values.trackVolume) v = 80; patchFails = tablesFail = false; plays[0] = 1; plays[1] = 2; typeOf[0] = typeOf[1] = 0; restored = brought = 0; mtProject.values.synthPart[1].gainDb = -3;
    now() = empty(32); for (int s = 0; s < 32; s += 4) note(8, s, 40 + s, SYNTH_INSTRUMENTS_START_IDX + 1); note(1, 2, 60, 4); note(1, 10, 61, 4); sample(4, 9000, 1); mtProject.values.actualPattern = 3; before = now(); ed.openFreeze();
}
static bool freeze(int into, int n = 20000, int seed = 5) { ed.openFreeze(); if (!ed.beginFreeze()) return false; sample(into, n, seed); const Pattern was = now(); ed.finishFreeze(into); return !same(was, now()); }
static bool opens() { ed.openFreeze(); return ed.canUnfreeze; }
int main()
{
    setUp(); begin(); select(1, 8, 0, 31); bool ok = freeze(9); const Pattern frozen = now(); int notes = 0; for (auto& t : frozen.track) for (auto& s : t.step) notes += s.note >= 0;
    CHECK("freeze: one note, the sound and its wavetables are kept in the project", ok && notes == 1 && sd.files.count("Workspace/patterns/frozen_1") && sd.files.count("Workspace/patterns/frozen_1_2.patch") && sd.files.count("Workspace/patterns/frozen_1.sounds"));
    ok = opens() && ed.unfreeze(false) && same(now(), before) && restored == 0; CHECK("unfreeze: untouched, it just does it", ok);
    now() = frozen; cursor(0, 0); int at = -1; for (int t = 0; t < 16; t++) if (now().track[t].step[0].note >= 0) at = t; cursor(at, 0); CHECK("unfreeze: with the cursor on its note", opens() && ed.unfreeze(false) && same(now(), before)); cursor(at, 1); now() = frozen; CHECK("unfreeze: not offered where it is not", !opens());
    // what is its sample?
    cursor(at, 0); snprintf(mtProject.instrument[9].sample.file_name, 20, "Other name"); CHECK("identity: renamed", opens() && ed.unfreeze(false) && same(now(), before));
    now() = frozen; sample(20, 20000, 5); now().track[at].step[0].instrument = 20; mtProject.instrument[9].isActive = 0; CHECK("identity: a copy in another place is known", opens() && ed.unfreeze(false) && same(now(), before));
    now() = frozen; sample(20, 20000, 6); now().track[at].step[0].instrument = 20; CHECK("identity: another sample of the same length is not it", !opens()); now() = frozen; note(3, 8, 60, 20); cursor(3, 8); CHECK("identity: nor elsewhere", !opens());
    sample(9, 20000, 6); now() = frozen; cursor(at, 0); ok = opens() && !ed.unfreeze(false) && said[0].find("sample was changed") != std::string::npos && same(now(), frozen); CHECK("identity: its own sample replaced by one of the same length: told, nothing changes before the answer", ok);
    sd.files.erase(sampleFile(9)); now() = frozen; CHECK("identity: its sample can't be read: told", opens() && !ed.unfreeze(false) && same(now(), frozen));
    // what was made since
    begin(); select(1, 8, 0, 31); freeze(9); const Pattern f2 = now(); note(5, 7, 48, 4); note(8, 4, 30, SYNTH_INSTRUMENTS_START_IDX); const Pattern edited = now(); cursor(at, 0); ok = opens() && !ed.unfreeze(false) && same(now(), edited) && said[0] == "2 steps were changed since the freeze"; CHECK("conflict: told, and nothing is replaced yet", ok && ed.freezeAsks == Asks::edited);
    ok = ed.unfreeze(true); bool there = now().track[5].step[7].note == 48 && now().track[8].step[4].note == 30; int back = 0; for (int s = 0; s < 32; s += 4) for (int t = 0; t < 16; t++) back += now().track[t].step[s].note == 40 + s && now().track[t].step[s].instrument == SYNTH_INSTRUMENTS_START_IDX + 1; CHECK("conflict: on free tracks, the new notes stay and all old ones are there", ok && there && back == 8);
    now() = edited; ok = opens() && !ed.unfreeze(false) && ed.unfreeze(false) && same(now(), before); CHECK("conflict: Replace brings back what was frozen", ok); now() = edited; opens(); ed.unfreeze(false); ed.openFreeze(); CHECK("conflict: Cancel, and it asks again next time", same(now(), edited) && ed.freezeAsks == Asks::nothing && !ed.unfreeze(false));
    now() = edited; for (int t = 0; t < 16; t++) if (now().track[t].step[20].note < 0) note(t, 20, 50, 4); ok = opens() && !ed.unfreeze(false) && ed.freezeAsks == Asks::editedNoRoom; const Pattern fullOne = now(); CHECK("conflict: no free track: only Replace", ok && !ed.unfreeze(true) && same(now(), fullOne));
    now() = f2; now().track[6].step[12] = now().track[at].step[0]; now().track[at].step[0] = empty(32).track[0].step[0]; cursor(6, 12); ok = opens() && !ed.unfreeze(false) && ed.unfreeze(false) && same(now(), before); CHECK("conflict: its note was moved: asked, then back without it", ok);
    // the sound
    begin(); select(1, 8, 0, 31); freeze(9); plays[1] = 77; typeOf[1] = 4; mtProject.values.synthPart[1].gainDb = 5; cursor(at, 0); ok = opens() && !ed.unfreeze(false) && same(now(), before) && ed.freezeAsks == Asks::sound && plays[1] == 77; CHECK("sound: another by now: the notes are back, the new sound stays until asked", ok && said[1] == "Synth 2 has another sound now");
    ok = ed.unfreeze(false) && plays[1] == 2 && typeOf[1] == 0 && mtProject.values.synthPart[1].gainDb == -3 && restored == 1 && brought == 1; CHECK("sound: Old Sound brings patch, settings and wavetables", ok);
    begin(); select(1, 8, 0, 31); freeze(9); mtProject.values.synthPart[0].gainDb = 9; cursor(at, 0); CHECK("sound: a synth that was not frozen is no matter", opens() && ed.unfreeze(false));
    // nothing goes before all of it is kept
    begin(); select(1, 8, 0, 31); patchFails = true; ok = !freeze(9) && mtProject.instrument[9].isActive && said[0] == "The notes were not replaced" && !opens(); patchFails = false; CHECK("safety: the patch can't be kept: the notes stay, the sample is there", ok); tablesFail = true; ok = !freeze(9) && !opens(); tablesFail = false; CHECK("safety: its wavetables can't be noted: the notes stay", ok && freeze(9));
    bool safe = true, whole = true; int replaced = 0, cuts = 0; for (int cut = 0; cut < 40; cut++) { begin(); select(1, 8, 0, 31); ed.openFreeze(); ed.beginFreeze(); sample(9, 20000, 5); sd.left = cut; ed.finishFreeze(9); const bool gone = !same(now(), before); sd.left = -1; safe &= gone || same(now(), before); PatternStore::open(Shelf::frozen); if (gone) { replaced++; cursor(at, 0); whole &= opens() && ed.unfreeze(false) && same(now(), before); } else cuts++; whole &= sd.open == 0; } CHECK("safety: the power or the card fails at any write: replaced only with everything kept", safe && whole && cuts > 5 && replaced > 5);
    // save, other project, open, restart
    begin(); select(1, 8, 0, 31); freeze(9); const Pattern f3 = now(); PatternStore::copySnapshots("Workspace", "Projects/A"); PatternStore::copySnapshots("Projects/A", "Projects/A_1"); for (auto i = sd.files.begin(); i != sd.files.end();) i = i->first.rfind("Workspace/patterns", 0) == 0 || i->first.rfind("Projects/A/", 0) == 0 ? sd.files.erase(i) : std::next(i); PatternStore::open(Shelf::frozen); cursor(at, 0); ok = !opens(); PatternStore::copySnapshots("Projects/A_1", "Workspace"); plays[1] = 50; ok = ok && opens() && !ed.unfreeze(false) && same(now(), before) && ed.unfreeze(false) && plays[1] == 2; CHECK("project: saved, duplicated, opened again: notes and sound come back", ok);
    now() = f3; mtProject.values.actualPattern = 9; CHECK("project: in a copy of the pattern too", opens() && ed.unfreeze(false) && same(now(), before));
    // equal renders of two patterns, and many
    begin(); select(1, 8, 0, 31); freeze(9); const Pattern one = now(); begin(); select(1, 8, 0, 31); freeze(9); mtProject.values.actualPattern = 4; now() = before; note(8, 4, 99, SYNTH_INSTRUMENTS_START_IDX + 1); const Pattern other = now(); select(1, 8, 0, 31); freeze(10); cursor(at, 0); CHECK("identity: two freezes that sound the same: each gets its own notes", opens() && ed.unfreeze(false) && same(now(), other)); (void)one;
    begin(); std::set<int> done; for (int i = 0; i < 48; i++) { now() = before; mtProject.values.actualPattern = i; select(1, 8, 0, 31); if (freeze(i, 3000 + i * 2, i)) done.insert(i); } now() = before; select(1, 8, 0, 31); ok = !freeze(0, 3000, 0) && said[1].find("48") == 0 && same(now(), before); CHECK("48 freezes are kept; the next one is refused, none is thrown away", ok && done.size() == 48);
    mtProject.instrument[7].isActive = 0; CHECK("unless a sample has left the project: its place is used", freeze(7, 5000, 99) && opens());
    printf(failed ? "FAILED: %d\n" : "passed: %d failed\n", failed); return failed != 0;
}
