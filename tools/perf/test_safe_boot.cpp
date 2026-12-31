#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
namespace sf = std::filesystem; static std::string root; static int checks = 0, failed = 0;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL %d (%s): ", __LINE__, #c); printf(__VA_ARGS__); printf("\n"); } } while (0)
constexpr char cWorkspacePath[] = "Workspace"; enum { fmIdle, fmLoading, fmLoadEnd, fmError }; enum { interfaceButton0 = 0, interfaceButton7 = 7, interfaceButtonShift = 28 };
enum { mtOperatingModeStartup, mtOperatingModeOpenProject, mtOperatingModeShowStartScreen, mtOperatingModeSafeBoot, mtOperatingModeRun, mtOperatingModePowerOffSequence, mtOperatingModeSleep };
struct FileSystem { bool card = true, renames = true; std::string P(const char* p) { return root + "/" + p; } bool isSdCardInserted() { return card; } bool exists(const char* p) { return sf::exists(P(p)); } bool rename(const char* a, const char* b) { if (!renames) return false; sf::rename(P(a), P(b)); return true; } };
struct Buttons { int down = -1; bool isButtonPressed(int b) { return b == down; } }; struct Platform { Buttons b; Buttons* getButtons() { return &b; } };
static void put(const std::string& p, const std::string& t) { sf::create_directories(sf::path(root + "/" + p).parent_path()); std::ofstream(root + "/" + p) << t; }
struct Manager // as in fileManager.cpp and fileManagerWorkspace.cpp
{
    int status = fmIdle; bool suspended = false, unreadable = false; std::string opened; void setWorkspaceSaveSuspended(bool s) { suspended = s; } int getStatus() { return status; } void clearStatus() { status = fmIdle; }
    bool openProjectFromWorkspace() { if (status != fmIdle || !sf::exists(root + "/Workspace/project.mt")) return false; std::string s; std::getline(std::ifstream(root + "/Workspace/project.mt"), s); if (unreadable && s != "new") { status = fmError; return true; } opened = s; status = fmLoadEnd; return true; }
    bool createNewProjectInWorkspace() { sf::remove_all(root + "/Workspace"); put("Workspace/project.mt", "new"); return true; } // clearWorkspace()
    void autosave() { if (!suspended && sf::exists(root + "/Workspace")) put("Workspace/project.mt", opened.empty() ? "EMPTY" : opened); } // every 10 s
} newFileManager;
struct Popups { std::string a, b; void showInfoPopup(const char* x, const char* y) { a = x; b = y; } void hideInfoPopup() { a = ""; } void show(int, const char* x, const char* y = "") { a = x; b = y; } } mtPopups;
struct Display { void setControlShow(int) {} } display; namespace FileRecovery { static void recover(FileSystem*) {} }
static uint32_t now = 0; struct elapsedMillis { uint32_t from = 0; elapsedMillis& operator=(uint32_t v) { from = now - v; return *this; } operator uint32_t() const { return now - from; } };
bool twSafeBoot = false; static int unsafe = 0, waits = 0, direct = 0; static bool open = true; static int twStartIsUnsafe() { return unsafe; } static void twStartWaits() { waits++; open = false; } static void twStartGoesOn() { open = true; } static void twStartWorked() { unsafe = 0; open = false; } static void twDisplayDirect() { direct++; }
struct Interface
{
    FileSystem fsys; FileSystem* fileSystem = &fsys; Platform pf; Platform* platform = &pf; int operatingMode = mtOperatingModeStartup, startScreenControl = 0, startProjectLoadingProgress = 100, fileManagerPopupEnabled = 0; elapsedMillis startTimer; bool startSettled = false, shiftAtStart = false, startFinished = false; char keptWorkspace[24]{};
    void doStartTasks() { startTimer = 0; newFileManager.setWorkspaceSaveSuspended(true); } void hideDisplayNoSdCard() {} void showDisplayNoSdCard() {} void hideStartScreen() {} void processPowerOffSequence() {} bool isAudioOutMuted() { return false; } void unmuteAudioOutByKey() {} void updateConfig(bool) {}
    void processStartScreen() { if (detectProjectLoadState()) { operatingMode = mtOperatingModeRun; startTimer = 0; } }
    uint8_t detectProjectLoadState(); void openStartupProject(); bool keepWorkspace(); void openNewProject(); void startSafeBoot(); void processSafeBoot(); void processOperatingMode();
    void run(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 20) { now += 20; processOperatingMode(); if (now % 10000 == 0) newFileManager.autosave(); } }
};
#include "functions.h"
using Tree = std::map<std::string, std::string>;
static Tree tree(const std::string& dir) { Tree t; for (auto& e : sf::recursive_directory_iterator(root + "/" + dir)) if (e.is_regular_file()) t[e.path().string().substr(root.size() + 1 + dir.size())] = std::string(std::istreambuf_iterator<char>(std::ifstream(e.path()).rdbuf()), {}); return t; }
int main(int, char** v)
{
    const auto card = [&](const char* n) { root = std::string(v[1]) + "/" + n; put("Workspace/project.mt", "last"); put("Workspace/patterns/pattern_01.mtp", "not saved yet"); put("Projects/Mine/project.mt", "mine"); put("Crafty/TableIndex.txt", "a\r\nb\r\n"); newFileManager = {}; twSafeBoot = false; unsafe = 0; waits = 0; mtPopups = {}; };
    { card("normal"); Interface i; i.run(20000); CHECK(newFileManager.opened == "last" && i.operatingMode == mtOperatingModeRun && !twSafeBoot && !open, "%s", newFileManager.opened.c_str()); CHECK(!i.keptWorkspace[0], "kept"); }
    for (int how = 0; how < 2; how++) // Shift; two crashes before
    {
        card(how ? "crashed" : "shift"); const Tree was = tree(""); Interface i; if (how) unsafe = 1; else i.pf.b.down = interfaceButtonShift; i.run(1000); i.pf.b.down = -1; i.run(65000);
        CHECK(i.operatingMode == mtOperatingModeSafeBoot && twSafeBoot && newFileManager.opened.empty() && !open, "must ask"); CHECK(tree("") == was, "waiting has changed the card"); CHECK(!mtPopups.a.empty(), "text");
        i.fsys.card = false; i.run(3000); i.fsys.card = true; i.run(3000); CHECK(i.operatingMode == mtOperatingModeSafeBoot && tree("") == was, "card out and in"); i.run(12000); CHECK(tree("") == was, "changed");
        i.pf.b.down = interfaceButton0; i.run(100); i.pf.b.down = -1; i.run(20000); CHECK(newFileManager.opened == "last" && i.operatingMode == mtOperatingModeRun && !unsafe, "button 1: the last project"); CHECK(tree("") == was, "opened, and the card differs");
    }
    { card("new"); const Tree was = tree("Workspace"), rest = tree("Projects"); Interface i; unsafe = 1; i.run(1000); i.pf.b.down = interfaceButton7; i.run(100); i.pf.b.down = -1; i.run(20000); CHECK(newFileManager.opened == "new" && i.operatingMode == mtOperatingModeRun, "button 8: a new one"); CHECK(tree("Workspace_kept_01") == was, "the last state is not whole"); CHECK(tree("Projects") == rest && tree("Crafty").size() == 1, "others"); CHECK(!strcmp(i.keptWorkspace, "Workspace_kept_01") && mtPopups.b == "Workspace_kept_01", "told: %s", mtPopups.b.c_str());
      newFileManager.opened = ""; newFileManager.status = fmIdle; twSafeBoot = false; put("Workspace/patterns/x", "second"); const Tree second = tree("Workspace"); Interface k; unsafe = 1; k.run(1000); k.pf.b.down = interfaceButton7; k.run(100); k.pf.b.down = -1; k.run(20000); CHECK(tree("Workspace_kept_01") == was && tree("Workspace_kept_02") == second, "the second one"); }
    { card("failing"); const Tree was = tree(""); Interface i; unsafe = 1; i.fsys.renames = false; i.run(1000); i.pf.b.down = interfaceButton7; i.run(100); i.pf.b.down = -1; i.run(20000); CHECK(tree("") == was && i.operatingMode == mtOperatingModeSafeBoot, "a card that can't rename"); i.pf.b.down = interfaceButton0; i.run(100); i.pf.b.down = -1; i.run(9000); CHECK(newFileManager.opened == "last", "button 1 after that"); }
    { card("unreadable"); const Tree was = tree("Workspace"); newFileManager.unreadable = true; Interface i; i.run(20000); CHECK(newFileManager.opened == "new" && tree("Workspace_kept_01") == was, "a project that can't be read must be kept"); }
    { card("nocard"); Interface i; i.fsys.card = false; const Tree was = tree(""); i.run(30000); CHECK(tree("") == was && !open && waits > 0, "no card"); i.fsys.card = true; i.run(20000); CHECK(newFileManager.opened == "last" && tree("") == was, "card put in later"); }
    { root = std::string(v[1]) + "/fresh"; sf::create_directories(root); newFileManager = {}; twSafeBoot = false; unsafe = 0; Interface i; i.run(20000); CHECK(newFileManager.opened == "new" && !i.keptWorkspace[0], "a new card"); }
    printf("Safe Boot: %d checks, %d failed\n", checks, failed); return failed != 0;
}
