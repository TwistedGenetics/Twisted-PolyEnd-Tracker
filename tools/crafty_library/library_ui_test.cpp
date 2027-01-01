// Twisted (TG-153, TG-156): the CRAFTY library screen (CraftyLibraryUi.cpp itself) on the library's own banks, as it is turned.
//   library_ui_test <scratch folder with Crafty/Banks/Library>
#define main bank_test_main
#include "bank_test.cpp"
#undef main
#include <set>
#include <filesystem>
#include "fake_patch.h"
void disableAudioInterrupt() {}
void enableAudioInterrupt() {}
namespace twisted_favourites { void restart(); }
#include "Favourites.h"
#include "CraftyLibraryUi.cpp"
Display display; Popups mtPopups; Project mtProject; Files newFileManager; Globals interfaceGlobals; Seq sequencer; Engine engine; cInstrumentEditor instrumentEditor;
uint8_t externalRamScratchBuff[1024 * 1024] __attribute__((aligned(8)));
FileSystem* testCard;
bool Buttons::isButtonPressed(int b) { return b == interfaceButtonShift ? shift : b == interfaceButton5 && note; }
uint32_t cInstrumentEditor::twNowMs() const { return testMs; }
static int clicks = 0;
int twBrowseSteps(int16_t v) { return twisted_browse::step(v, clicks, instrumentEditor.b.shift); }
static cInstrumentEditor& E = instrumentEditor;
static std::string at() { return E.list2Data.data[E.list2Data.start]; }
static std::string bank() { return E.list1Data.data[E.list1Data.start]; }
static void turn(int n, int accelerated) { clicks = n; E.ip->pot(accelerated); }
static void pass(int ms = 5, int n = 1) { while (n--) { testMs += ms; twCraftyLibraryUpdate(testMs); } }
int main(int, char** a)
{
    MockFs fs(a[1]); testCard = &fs;
    FakePatch patch; E.synth.patch = &patch;
    patch.m.instrumentTypeId = static_cast<int>(polysynth::InstrumentTypeId::kCraftySynth);
    auto open = [&] { twCraftyLoadBegin(); twCraftyLoadExtras([] {}); E.ip->press(interfaceButton0); };
    open();
    const int banks = E.list1Data.length, first = E.list2Data.length;
    printf("%d banks on the screen, the first with %d presets: %s, %s\n", banks, first, bank().c_str(), at().c_str());
    EXPECT(E.list1Data.data[0] == std::string("* Favourites") && bank().substr(0, 2) == "01", "opens on the first bank");
    // the names of the bank
    Entry e; std::string path = std::string(kLibraryDir) + "/" + bank() + ".crbank";
    for (int i = 0; i < first; i++) { readEntry(&fs, path.c_str(), i, e); EXPECT(std::string(E.list2Data.data[i]) == e.patch.name, "name %d", i); }
    // turning fast: every click is one preset, nothing is read until it rests
    fs.reads = 0;
    const int applied = patch.v.size();
    for (int i = 0; i < 6; i++) { turn(3, 14); testMs += 100; twCraftyLibraryUpdate(testMs); }
    EXPECT(E.list2Data.start == 18 && fs.reads == 0 && (int)patch.v.size() == applied, "18 clicks: at %d, %ld reads", E.list2Data.start, fs.reads);
    E.b.note = true;
    pass(151);
    readEntry(&fs, path.c_str(), 18, e);
    cr_patch_t now; crafty_library::effectivePatch(patch, now);
    EXPECT(crafty_library::sameSound(now, e.patch) && E.synth.notes == 1, "the preset it rests on plays");
    E.b.note = false;
    E.b.shift = true; turn(1, 1); EXPECT(E.list2Data.start == 28, "SHIFT: ten"); turn(-9, -200); EXPECT(E.list2Data.start == 0, "the start"); E.b.shift = false;
    turn(-1, -1); EXPECT(E.list2Data.start == 0, "stays at the start");
    turn(5, 43); E.ip->press(interfaceButton5); // Preview before it has rested: plays what is highlighted
    readEntry(&fs, path.c_str(), 5, e); crafty_library::effectivePatch(patch, now);
    EXPECT(crafty_library::sameSound(now, e.patch), "Preview at once");
    // favourites: three of them, in two banks
    pass(200, 60);
    E.ip->press(interfaceButtonInsert); EXPECT(at() == std::string("* ") + e.patch.name && mtPopups.a == "Favourite", "marked: %s", at().c_str());
    turn(4, 26); E.ip->press(interfaceButtonInsert); const std::string second = at().substr(2);
    E.ip->press(interfaceButtonRight); EXPECT(bank().substr(0, 2) == "02" && E.list2Data.start == 0, "next bank");
    turn(2, 1); E.ip->press(interfaceButtonInsert); const std::string third = at().substr(2);
    E.ip->press(interfaceButtonLeft); E.ip->press(interfaceButtonLeft);
    EXPECT(bank() == "* Favourites" && E.list2Data.length == 3 && at() == e.patch.name && std::string(E.list2Data.data[1]) == second && std::string(E.list2Data.data[2]) == third, "the favourites");
    turn(2, 1); pass(200); fs.reads = 0;
    E.ip->press(interfaceButton7); EXPECT(E.closed == 1 && E.synth.name == third, "a favourite loads: %s", E.synth.name.c_str());
    // open again (after a restart of the favourites): on that preset in its own bank, marked as the part's sound and a favourite
    twisted_favourites::restart();
    open(); pass(5, 100);
    EXPECT(bank().substr(0, 2) == "02" && at() == "=* " + third, "found again: %s %s", bank().c_str(), at().c_str());
    turn(1, 1); pass(200); E.ip->press(interfaceButtonLeft); E.ip->press(interfaceButtonLeft);
    EXPECT(E.list2Data.length == 3 && std::string(E.list2Data.data[0]) == e.patch.name, "favourites after a restart");
    E.ip->press(interfaceButtonInsert); EXPECT(E.list2Data.length == 2 && at() == second && mtPopups.a == "No longer a favourite", "one less");
    E.ip->press(interfaceButtonInsert); E.ip->press(interfaceButtonInsert); EXPECT(at() == "(none: Insert)", "none: %s", at().c_str());
    E.ip->press(interfaceButton7); E.ip->press(interfaceButtonInsert); turn(1, 1); EXPECT(E.closed == 1, "nothing to load");
    E.ip->press(interfaceButton6); EXPECT(E.closed == 2 && E.reverted == 1, "Cancel");
    pass(500, 3); EXPECT(!E.ip->f0[interfaceButtonInsert], "Insert is free again");
    // a part's sound far from where the list opens is found in the background, unless the list is being used
    fs.reads = 0; open(); const long opening = fs.reads; int passes = 0; long most = 0;
    for (; passes < banks + 2; passes++) { fs.reads = 0; pass(); most = std::max(most, fs.reads); }
    printf("opening reads the card %ld times; the search, one bank a pass, at most %ld times\n", opening, most);
    // every bank opens and every name is whole
    int presets = 0;
    for (int b = 0; b < banks; b++) { E.ip->press(interfaceButtonRight); for (int i = 0; i < E.list2Data.length; i++) EXPECT(std::strlen(E.list2Data.data[i]) >= 2 && std::strlen(E.list2Data.data[i]) <= 14, "name"); if (bank()[0] != '*') presets += E.list2Data.length; }
    printf("%d presets listed\n", presets);
    { // TG-106
        // TWP-091: the letters come in by the pads, as on the Tracker, and no pad plays a note meanwhile
        auto pad = [&](int n) { EXPECT(E.ip->pads, "the pads do something"); if (E.ip->pads) { E.ip->pads(uint8_t(n), buttonPress, 100); E.ip->pads(uint8_t(n), buttonRelease, 0); } };
        auto search = [&](const char* text) { E.ip->press(interfaceButton1); EXPECT(E.keyboardManager.on, "the keyboard"); { const int notes = E.padNotes; E.ip->press(interfaceButton1); pad(3); pad(7); pad(11); E.ip->press(interfaceButtonDelete); EXPECT(E.keyboardManager.name == "dh" && E.padNotes == notes, "the pads type, Delete takes one away: %s", E.keyboardManager.name.c_str()); } fs.reads = 0; pass(300, 20); EXPECT(fs.reads == 0, "nothing is read while typing"); E.keyboardManager.name = text; E.ip->press(interfaceButton7); { const int notes = E.padNotes; pad(5); EXPECT(E.padNotes == notes + 1 && !E.ip->f0[interfaceButtonDelete], "afterwards they play again"); } };
        std::vector<std::string> all_banks; for (auto& f : std::filesystem::directory_iterator(std::string(a[1]) + kLibraryDir)) all_banks.push_back(f.path().filename().string());
        auto low = [](std::string s) { for (auto& c : s) c = (char)tolower(c); return s; };
        std::vector<std::string> all; for (int b = 1; b < banks; b++) { E.ip->press(interfaceButtonRight); if (bank()[0] == '*') E.ip->press(interfaceButtonRight); for (int i = 0; i < E.list2Data.length; i++) { std::string n = E.list2Data.data[i]; while (n[0] == '=' || n[0] == '*' || n[0] == ' ') n = n.substr(1); all.push_back(n); } }
        for (const char* text : { "reese", "SUB", "a", "stab" }) {
            search(text); EXPECT(!E.keyboardManager.on && bank() == std::string("Found: ") + text && at() == "(looking)", "looks: %s %s", bank().c_str(), at().c_str());
            const int plays = patch.v.size(); (void)plays; pass(20, banks + 20); std::multiset<std::string> want, got; for (auto& n : all) if (low(n).find(low(text)) != std::string::npos) want.insert(n);
            int marked = 0; for (int i = 0; i < E.list2Data.length; i++) { std::string n = E.list2Data.data[i]; if (n[0] == '*' || n[0] == '=') { marked++; while (n[0] == '=' || n[0] == '*' || n[0] == ' ') n = n.substr(1); } got.insert(n); }
            printf("      '%s': %zu presets\n", text, got.size()); if (want.size() > 1024) EXPECT(got.size() == 1024 && bank()[6] == (char)49, "a page"); else EXPECT(got == want, "'%s' finds %zu of %zu", text, got.size(), want.size()); }
        { // more than a page: a user's own banks, so that 'z' is in 2,500 names
            const std::string user = std::string(a[1]) + kUserDir + "/"; std::filesystem::create_directories(user); std::vector<std::string> mine; Entry base{}; EXPECT(readEntry(&fs, (std::string(kLibraryDir) + "/" + all_banks.front()).c_str(), 0, base) == Status::kOk, "a preset to copy"); int k = 0;
            for (int b = 0; b < 3; b++) { const std::string p = std::string(kUserDir) + "/Big " + char('A' + b) + ".crbank"; for (int i = 0; i < (b < 2 ? 1000 : 500); i++, k++) { Entry x = base; snprintf(x.patch.name, sizeof x.patch.name, "qZz %d", k); mine.push_back(x.patch.name); if (append(&fs, p.c_str(), "Big", x, 1000 + k) != Status::kOk) { EXPECT(false, "a big bank, %d", k); break; } } }
            E.ip->press(interfaceButton6); open(); pass(5, 200); const int more = E.list1Data.length; search("QZ "); EXPECT(at() == "(looking)", "looks"); pass(20, more + 20);
            EXPECT(bank() == "Found 1/3: QZ" && E.list2Data.length == 1024 && mtPopups.a == "2500 found, 1 to 1024 here", "a page of them, and says so: %s, %d, %s", bank().c_str(), E.list2Data.length, mtPopups.a.c_str());
            std::vector<std::string> seen; auto take = [&] { for (int i = 0; i < E.list2Data.length; i++) seen.push_back(E.list2Data.data[i]); }; take(); turn(2000, 1); EXPECT(at() == mine[1023], "the last of the page: %s", at().c_str()); turn(1, 1); EXPECT(at() == "(looking)" && mtPopups.a == "1025 to 2048 of 2500", "on past it: %s", mtPopups.a.c_str()); turn(5, 3); pass(20, more + 20); EXPECT(at() == mine[1024], "the next page begins: %s", at().c_str()); take(); turn(2000, 1); turn(1, 1); pass(20, more + 20); take(); EXPECT(seen == mine && bank() == "Found 3/3: QZ", "every one of 2,500, once, in order (%zu)", seen.size());
            turn(2000, 1); turn(5, 1); pass(20, more + 5); EXPECT(at() == mine[2499], "nothing after the last page"); turn(-2000, -1); turn(-1, -1); pass(20, more + 20); EXPECT(at() == mine[2047] && bank() == "Found 2/3: QZ", "back over the start: the end of the page before: %s", at().c_str()); E.ip->press(interfaceButtonRight); E.ip->press(interfaceButtonLeft); pass(20, 5); EXPECT(at() == mine[1024] && bank() == "Found 2/3: QZ", "another bank and back: still this page");
            turn(7, 1); pass(200, 5); E.ip->press(interfaceButton7); EXPECT(E.synth.name == mine[1031], "loads the one that is shown: %s", E.synth.name.c_str()); std::filesystem::remove_all(user); std::filesystem::create_directories(user); open(); pass(5, 60); }
        search("reese"); pass(20, banks + 20); turn(3, 5); const std::string name = at(); pass(200); E.ip->press(interfaceButtonInsert); EXPECT(at() == "* " + name && E.list2Data.start == 3, "a found one becomes a favourite and stays: %s", at().c_str()); E.ip->press(interfaceButtonInsert); EXPECT(at() == name, "and no longer");
        const int closed = E.closed; E.ip->press(interfaceButton7); EXPECT(E.closed == closed + 1 && E.synth.name == name, "a found preset loads: %s", E.synth.name.c_str());
        open(); pass(5, 60); EXPECT(E.list1Data.data[0] == std::string("* Favourites") && at().find(name) != std::string::npos && bank()[0] != 'F', "opens where it lies in its own bank: %s, %s", bank().c_str(), at().c_str());
        search("zzqx"); pass(20, banks + 20); EXPECT(at() == "(none)", "nothing found: %s", at().c_str()); E.ip->press(interfaceButton7); E.ip->press(interfaceButton3); EXPECT(E.closed == closed + 1, "nothing to load");
        search("  "); pass(20, 60); EXPECT(bank() == "* Favourites", "nothing typed: the favourites again"); E.ip->press(interfaceButton1); E.ip->press(interfaceButtonLeft); EXPECT(E.keyboardManager.moves > 0 && bank() == "* Favourites", "the arrows are the keyboard's"); E.ip->press(interfaceButton6); EXPECT(!E.keyboardManager.on && bank() == "* Favourites", "Cancel"); { const int notes = E.padNotes; pad(5); EXPECT(E.padNotes == notes + 1, "after Cancel the pads play"); }
    }
    { // CE-032
        E.ip->press(interfaceButton6); mtPopups.a.clear(); open(); EXPECT(mtPopups.a.find("missing") == std::string::npos, "a whole library: no message");
        E.ip->press(interfaceButton6); std::string one; for (auto& f : std::filesystem::directory_iterator(std::string(a[1]) + kLibraryDir)) if (f.path().extension() == ".crbank") one = f.path().string(); EXPECT(!one.empty(), "a bank to take away"); rename(one.c_str(), (one + ".off").c_str()); open(); EXPECT(mtPopups.a == "Part of the CRAFTY library is missing", "a bank less: says so (%s)", mtPopups.a.c_str()); rename((one + ".off").c_str(), one.c_str()); E.ip->press(interfaceButton6); open(); }
    twCraftyLibraryLeft(); fs.reads = 0; pass(500, 5); EXPECT(fs.reads == 0, "left: nothing more is read");
    printf(g_fail ? "library screen: %d FAILED\n" : "library screen: passed\n", g_fail);
    return g_fail != 0;
}
