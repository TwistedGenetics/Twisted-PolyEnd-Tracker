// Twisted: see test_file_screen.py
#include "file_screen_stub.h"
#include "FileManagerModule.h"
#include "FileRecovery.h"
extern "C" {
#include "diskio.h"
}
#include <set>
uint8_t externalRamScratchBuff[SHARED_SCRATCH_MEMORY_SIZE]; Manager newFileManager; static FileSystem fs; static FATFS volume;
constexpr uint32_t kSectors = 80000; static std::vector<uint8_t> card(kSectors * 512ull); static uint32_t writeAllowed = ~0u;
extern "C" DSTATUS disk_initialize(BYTE) { return 0; }
extern "C" DSTATUS disk_status(BYTE) { return 0; }
extern "C" DRESULT disk_read(BYTE, BYTE* to, LBA_t s, UINT n) { memcpy(to, &card[s * 512ull], n * 512ull); return RES_OK; }
extern "C" DRESULT disk_write(BYTE, const BYTE* from, LBA_t s, UINT n) { memcpy(&card[s * 512ull], from, n * 512ull); return RES_OK; }
extern "C" DRESULT disk_ioctl(BYTE, BYTE cmd, void* to) { if (cmd == GET_SECTOR_COUNT) *(LBA_t*)to = kSectors; if (cmd == GET_SECTOR_SIZE) *(WORD*)to = 512; if (cmd == GET_BLOCK_SIZE) *(DWORD*)to = 1; return RES_OK; }
bool compareStrings(const char* a, const char* b) { return strcasecmp(a, b) < 0; }
void polystrncpy(char* to, const char* from, int n) { snprintf(to, n, "%s", from); }
bool FileSystem::removeDirWithFiles(const char* p)
{
    std::vector<std::pair<std::string, bool>> in; DIR d; FILINFO i; if (f_opendir(&d, p) != FR_OK) return false;
    while (f_readdir(&d, &i) == FR_OK && i.fname[0]) in.push_back({ std::string(p) + "/" + i.fname, (i.fattrib & AM_DIR) != 0 });
    f_closedir(&d); for (auto& [n, sub] : in) if (!(sub ? removeDirWithFiles(n.c_str()) : f_unlink(n.c_str()) == FR_OK)) return false;
    return f_unlink(p) == FR_OK;
}
void FileSystem::listDirContents(const char* path, DirContentType type, std::function<bool(const char*)> filter, char* names, int bytes, int longest, int& count, char** list) // as FileSystemImpl.cpp
{
    DIR d; FILINFO i; int n = 0; if (f_opendir(&d, path) != FR_OK) { count = 0; return; }
    while (n < count && f_readdir(&d, &i) == FR_OK && i.fname[0])
    {
        const bool sub = i.fattrib & AM_DIR; if (sub != (type == kFolders) || i.fname[0] == '.' || (filter && !filter(i.fname))) continue;
        const int len = strlen(i.fname) + 1 + sub; if (len > bytes) break; if (len > longest) continue;
        list[n++] = names; if (sub) *names = '/'; strcpy(names + sub, i.fname); names += len; bytes -= len;
    }
    f_closedir(&d); count = n; std::sort(list, list + n, [](const char* a, const char* b) { return compareStrings(a, b); });
}
static std::vector<uint8_t> project(const std::string& where) { std::vector<uint8_t> v(3000, 0x55); snprintf((char*)v.data(), 300, "project %s", where.c_str()); return v; }
void Manager::updateProjectFileMetadata(const char* dir, const char* finalPath) { const std::string f = std::string(dir) + "/project.mt"; if (!fs->exists(f.c_str())) return; const auto v = project(finalPath ? finalPath : dir); FileRecovery::replaceFile(fs, f.c_str(), v.data(), v.size()); }
static void put(const std::string& p, const std::vector<uint8_t>& v) { auto [o, h] = fs.openFile(p.c_str(), FileSystem::kWriteCreateNew); if (!o || fs.writeFile(v.data(), v.size(), h) != (int32_t)v.size()) abort(); fs.closeFile(h); }
using Tree = std::map<std::string, std::vector<uint8_t>>;
static void read(const std::string& dir, Tree& t)
{
    DIR d; FILINFO i; if (f_opendir(&d, dir.c_str()) != FR_OK) { printf("FAIL  can't open %s\n", dir.c_str()); exit(1); }
    std::vector<std::pair<std::string, bool>> in; while (f_readdir(&d, &i) == FR_OK && i.fname[0]) in.push_back({ dir + (dir.empty() ? "" : "/") + i.fname, (i.fattrib & AM_DIR) != 0 }); f_closedir(&d);
    for (auto& [n, sub] : in) { if (sub) { read(n, t); continue; } auto [o, h] = fs.openFile(n.c_str()); std::vector<uint8_t> v(o ? fs.getFileSize(h) : 0); if (!o || fs.readFile(v.data(), v.size(), h) != (int32_t)v.size()) { printf("FAIL  can't read %s\n", n.c_str()); exit(1); } fs.closeFile(h); t[n] = v; }
}
static void push(int b, uint8_t s = buttonPress) { if (s == buttonPress && inputs.b0.count(b)) inputs.b0[b](); if (s == buttonPress && inputs.b1.count(b)) inputs.b1[b](b); if (inputs.both.count(b)) inputs.both[b](s); }
using Modal = cFileManagerModule::ModalState;
int main()
{
    int failed = 0; auto check = [&](bool ok, const char* what) { failed += !ok; printf("%s  %s\n", ok ? "ok  " : "FAIL", what); };
    MKFS_PARM p{ FM_EXFAT | FM_SFD, 1, 1, 512, 4096 }; std::vector<uint8_t> work(4096); if (f_mkfs("", &p, work.data(), work.size()) != FR_OK || f_mount(&volume, "", 1) != FR_OK) abort();
    newFileManager.fs = &fs; for (auto& v : mixAmpLogValues) v = 0.5f;
    for (const char* d : { "Samples", "Samples/Breaks", "Projects", "Projects/Live", "Projects/Night Drive", "Workspace", "System" }) f_mkdir(d);
    for (int i = 0; i < 12; i++) put("Samples/break " + std::to_string(i) + ".wav", std::vector<uint8_t>(1000 + i * 9000, 1 + i)); // every file has its own byte
    put("Samples/Breaks/amen.wav", std::vector<uint8_t>(70000, 40)); put("Samples/Breaks/bass.pti", std::vector<uint8_t>(500, 41));
    put("Projects/Live/project.mt", project("Projects/Live")); put("Projects/Live/s.wav", std::vector<uint8_t>(900, 42)); put("Projects/Night Drive/project.mt", project("Projects/Night Drive")); put("Projects/Night Drive/n.wav", std::vector<uint8_t>(4000, 43)); put("Workspace/project.mt", std::vector<uint8_t>(600, 44));
    Tree was; read("", was);
    auto& m = fileManagerModule; m.initDisplayControls(); m.start(0);
    auto settle = [&] { for (int i = 0; i < 100000 && m.getModalState() == Modal::kProgress; i++) m.update(); };
    // both panes at the root: folders Projects, Samples, System, Workspace
    auto to = [&](const char* name) { for (int i = 0; i < 30; i++) push(interfaceButtonUp); for (int i = 0; i < 30; i++) { auto* l = (strList*)display.data[display.value[9] == 0 ? 11 : 13]; const char* e = l->data[display.value[display.value[9] == 0 ? 11 : 13]]; if (!strcmp(e + (e[0] == '/'), name)) return true; push(interfaceButtonDown); } return false; };
    int frame = -1; for (int i = 0; i < display.n; i++) if (!display.list[i] && display.data[i]) { frame = i; break; }
    std::vector<int> lists; for (int i = 0; i < display.n; i++) if (display.list[i]) lists.push_back(i);
    auto find = [&](const char* name) { const int c = lists[display.value[frame]]; for (int i = 0; i < 40; i++) push(interfaceButtonUp); for (int i = 0; i < 40; i++) { auto* l = (strList*)display.data[c]; const char* e = l->data[display.value[c]]; if (!strcmp(e + (e[0] == '/'), name)) return true; push(interfaceButtonDown); } printf("no %s\n", name); return false; }; (void)to;
    bool ok = find("Samples"); push(interfaceButton0); ok &= find("Breaks"); push(interfaceButton3); check(ok && m.getModalState() == Modal::kConfirmDelete, "copy a folder: asks first");
    push(interfaceButton7); settle(); check(fs.getFileSize("Breaks/amen.wav") == 70000 && mtPopups.last == "Copied 1 item(s)", "Yes: it is in the other pane's folder");
    push(interfaceButton3); push(interfaceButton7); settle(); ok = m.getModalState() == Modal::kCollisionPrompt; push(interfaceButton4); settle(); check(ok && fs.exists("Breaks_1/amen.wav"), "again: Already exists, Keep both");
    push(interfaceButtonRight); find("Projects"); push(interfaceButton0); find("Live"); push(interfaceButton5); check(mtPopups.last == "Cannot delete protected item", "the open project can't be deleted"); push(interfaceButton6); check(mtPopups.last == "Cannot rename protected item", "nor renamed");
    find("Night Drive"); push(interfaceButton6); ModuleBase::keyboardManager.name = "Rollers"; push(interfaceButton7); { Tree t; read("", t); check(t.count("Projects/Rollers/project.mt") && t["Projects/Rollers/project.mt"] == project("Projects/Rollers") && !t.count("Projects/Night Drive/project.mt"), "a project gets another name, and knows it"); }
    push(interfaceButton1); ModuleBase::keyboardManager.name = "bad/name"; push(interfaceButton7); check(mtPopups.last == "Invalid name", "a name that can't be"); ModuleBase::keyboardManager.name = "Ideas"; push(interfaceButton7); check(fs.exists("Projects/Ideas"), "New Folder");
    f_mkdir("Themes"); put("Themes/Night.json", std::vector<uint8_t>(800, 50)); f_mkdir("Patches"); put("Patches/a.patch", std::vector<uint8_t>(300, 51)); // the migration (CE-024)
    buttonState.shift = true; push(interfaceButtonShift); push(interfaceButton7); settle(); ok = m.getModalState() == Modal::kConfirmDelete && !strcmp(mtPopups.lines[0], "Copy 2 files, 1.1 KB, to System?"); if (!ok) printf("  '%s' '%s'\n", mtPopups.lines[0], mtPopups.lines[1]);
    check(ok && !fs.exists("System/Themes"), "Shift + System Folder: looks first, then asks"); push(interfaceButton6); check(m.getModalState() == Modal::kBrowse && !SdPaths::isSystemInUse(&fs), "Cancel");
    push(interfaceButton7); settle(); push(interfaceButton7); settle(); check(SdPaths::isSystemInUse(&fs) && fs.exists("System/Synths/Patches/a.patch") && fs.exists("Patches/a.patch") && mtPopups.last == "System in use. 2 files copied", "Yes: System is in use, the old folders are still there");
    push(interfaceButton7); settle(); push(interfaceButton7); settle(); check(!SdPaths::isSystemInUse(&fs) && fs.exists("System/Synths/Patches/a.patch"), "and back"); buttonState.shift = false; push(interfaceButtonShift, buttonRelease);
    { // TG-005
      buttonState.shift = true; push(interfaceButtonShift); push(interfaceButton5); check(!strcmp(mtPopups.lines[0], "Ideas") && !strcmp(mtPopups.lines[1], "All projects in this folder"), "a folder in Projects: for all projects in it"); push(interfaceButton7); find("Live"); const auto tools = [&](int button) { push(interfaceButton5); push(button); settle(); }; const auto close = [&] { if (m.getModalState() != Modal::kBrowse) push(interfaceButton6); settle(); };
      const auto inFiles = [&](const Tree& t) { int n = 0; for (auto& i : t) n += i.first.rfind("Project Backups/Live/Files/", 0) == 0; return n; }; Tree z; read("", z); bool same = true;
      tools(interfaceButton3); close(); Tree t; read("", t); for (auto& i : z) same &= t[i.first] == i.second; check(same && t.count("Project Backups/Live/0001.txt") && inFiles(t) > 0, "Back Up Project: a numbered backup, the project stays as it is");
      tools(interfaceButton3); close(); Tree u; read("", u); check(!u.count("Project Backups/Live/0002.txt") && inFiles(u) == inFiles(t), "again, nothing changed: no new one");
      newFileManager.changed = true; push(interfaceButton5); check(!strcmp(mtPopups.lines[1], "The open project, as it was last saved"), "it says that the last changes are not saved"); push(interfaceButton7); newFileManager.changed = false;
      const auto was = t["Projects/Live/s.wav"]; auto now = was; now[500] ^= 1; put("Projects/Live/s.wav", now); push(interfaceButton5); push(interfaceButton3); for (int i = 0; i < 2; i++) m.update(); push(interfaceButton6); settle(); close(); Tree v; read("", v); same = true; for (auto& i : t) same &= i.first == "Projects/Live/s.wav" || v[i.first] == i.second; check(same && !v.count("Project Backups/Live/0002.txt"), "cancelled: no half backup, the first one whole");
      tools(interfaceButton3); close(); Tree w; read("", w); check(w.count("Project Backups/Live/0002.txt") && inFiles(w) == inFiles(t) + 1, "one file changed: one file more"); put("Projects/Live/s.wav", was);
      buttonState.shift = false; push(interfaceButtonShift, buttonRelease); }
    { // TG-157 to 163
      buttonState.shift = true; push(interfaceButtonShift); push(interfaceButton5); check(m.getModalState() == Modal::kProjectTools && !strcmp(mtPopups.lines[0], "Live"), "Project Tools"); push(interfaceButton2); settle(); Tree t; read("", t); check(m.getModalState() == Modal::kConfirmDelete && !strncmp(mtPopups.lines[0], "Collect 2 files", 15) && !fs.exists("Project Archives/Live"), "Collect All: asks first");
      push(interfaceButton7); settle(); check(fs.exists("Project Archives/Live/archive.txt") && m.getModalState() == Modal::kBrowse, "Yes: the archive is there"); push(interfaceButton5); push(interfaceButton0); settle(); check(m.getModalState() == Modal::kConfirmDelete && fs.exists("Project Reports/Live.txt"), "Check Project: result and report"); push(interfaceButton6);
      push(interfaceButton5); push(interfaceButton2); settle(); push(interfaceButton7); m.update(); push(interfaceButton6); settle(); Tree u; read("", u); bool same = !fs.exists("Project Archives/Live_1") && !fs.exists("Project Archives/~COPYING.TMP"); for (auto& i : t) same &= i.first.find("Reports") != std::string::npos || u[i.first] == i.second; check(same, "cancelled: no half archive"); twSafeBoot = true; push(interfaceButton5); push(interfaceButton0); check(m.getModalState() == Modal::kBrowse, "not in Safe Boot"); twSafeBoot = false; buttonState.shift = false; push(interfaceButtonShift, buttonRelease); }
    { // TG-176, 180. Both panes go to the folders and back
      const auto tools = [&](int button) { buttonState.shift = true; push(interfaceButtonShift); push(interfaceButton5); push(button); settle(); buttonState.shift = false; push(interfaceButtonShift, buttonRelease); };
      find(".."); push(interfaceButton0); find("Project Archives"); push(interfaceButton0); find("Live"); tools(interfaceButton2); check(m.getModalState() == Modal::kConfirmDelete && !strncmp(mtPopups.lines[0], "Make a ZIP file of", 18), "on an archive: Make ZIP File, asks first");
      push(interfaceButton7); settle(); check(fs.exists("Project Archives/Live.zip") && fs.exists("Project Archives/Live/archive.txt"), "Yes: the ZIP is beside the folder");
      find("Live.zip"); tools(interfaceButton5); check(m.getModalState() == Modal::kConfirmDelete && !strncmp(mtPopups.lines[0], "Unpack Live?", 12), "on a ZIP: Unpack, asks first"); push(interfaceButton7); settle(); check(fs.exists("Project Archives/Live_1/archive.txt"), "it is unpacked beside the one that is there");
      find(".."); push(interfaceButton0); find("Project Backups"); push(interfaceButton0); find("Live"); push(interfaceButton0); find("0001.txt"); push(interfaceButton6); ModuleBase::keyboardManager.name = "Before the mix"; push(interfaceButton7); check(fs.exists("Project Backups/Live/0001.txt") && fs.exists("Project Backups/Live/0001 Before the mix.txt") && mtPopups.last == "Backup named", "Rename on a backup gives it a name, its list stays");
      find("0001 Before the mix.txt"); tools(interfaceButton6); check(ModuleBase::keyboardManager.name == "Before the mix", "Tools, Name Backup begins with the name it has"); ModuleBase::keyboardManager.name = "Final"; push(interfaceButton7); check(fs.exists("Project Backups/Live/0001 Final.txt") && !fs.exists("Project Backups/Live/0001 Before the mix.txt"), "another name");
      find(".."); push(interfaceButton0); find(".."); push(interfaceButton0); find("Projects"); push(interfaceButton0); find("Live"); }
    // any buttons, never Yes to Delete or Overwrite: nothing that was there may be lost
    Tree before; read("", before); std::set<std::vector<uint8_t>> kinds; for (auto& i : before) if (i.first.find("project.mt") == std::string::npos && i.first.find("archive.txt") == std::string::npos && i.first.find("Project Reports") == std::string::npos) kinds.insert(i.second);
    srand(5); long pushes = 0; int copies = 0;
    for (int k = 0; k < 60000; k++, pushes++)
    {
        const int b = rand() % 24; const bool deletes = mtPopups.info && mtPopups.lines[0] && !strncmp(mtPopups.lines[0], "Delete", 6);
        if (b < 8) { if (b == 7 && (deletes || m.getModalState() == Modal::kCollisionPrompt || (m.getModalState() == Modal::kBrowse && rand() % 50))) continue; push(b); if (rand() % 3) push(b, buttonRelease); }
        else if (b == 8) { buttonState.shift = true; push(interfaceButtonShift); } else if (b == 9) { buttonState.shift = false; push(interfaceButtonShift, buttonRelease); }
        else if (b == 10) push(interfaceButtonCopy); else if (b == 11 && !deletes) push(interfaceButtonDelete); else if (b == 12) { if (!deletes) push(interfaceButtonInsert); }
        else if (b < 15) push(interfaceButtonLeft + rand() % 2); else if (b == 15) inputs.pads(rand() % 48, rand() % 2, 90); else inputs.pot(rand() % 9 - 4);
        if (m.getModalState() == Modal::kProgress) { copies++; if (rand() % 4) settle(); else for (int i = rand() % 20; i > 0; i--) m.update(); }
        sequencer.playing = k % 2; if (switchedTo >= 0) { switchedTo = -1; m.stop(); if (engine.p.playing) { check(false, "still playing"); break; } memset(externalRamScratchBuff, 0xEE, sizeof(externalRamScratchBuff)); (void)strlen(mtPopups.last.c_str()); m.start(0); buttonState.shift = false; }
        uint64_t room; uint32_t c; fs.getFreeSpace(room, c); if (room < 3000000) // the card fills up: remove the copies in the root and go on
        { settle(); m.stop(); DIR d; FILINFO i; std::vector<std::string> gone; for (const char* in : { "Projects", "Project Backups", "Project Archives" }) { if (f_opendir(&d, in) != FR_OK) continue; while (f_readdir(&d, &i) == FR_OK && i.fname[0]) if (strcmp(i.fname, "Live") && strcmp(i.fname, "Rollers")) gone.push_back(std::string(in) + "/" + i.fname); f_closedir(&d); }
          Tree t; for (auto& g : gone) { Tree q; if (fs.nesDir_open(g.c_str())) { fs.nesDir_close(); read(g, q); } } (void)t; m.start(0); if (room < 300000) break; }
    }
    settle(); m.stop(); FileRecovery::recover(&fs); Tree now; read("", now); bool all = true; int left = 0;
    for (auto& v : kinds) { bool found = false; for (auto& i : now) found |= i.second == v; if (!found) printf("  lost: %zu bytes of %02x\n", v.size(), v.empty() ? 0 : v[0]); all &= found; } for (auto& i : now) if (i.first.find("TMP") != std::string::npos) { left++; printf("  left: %s\n", i.first.c_str()); }
    char text[160]; snprintf(text, sizeof(text), "%ld random presses, %d operations, some cancelled: every file still exists, whole; nothing unfinished left (%zu files)", pushes, copies, now.size()); check(all && left == 0 && copies > 50, text);
    check(now["Projects/Live/project.mt"] == was["Projects/Live/project.mt"] && now["Projects/Live/s.wav"] == was["Projects/Live/s.wav"] && now["Workspace/project.mt"] == was["Workspace/project.mt"], "the open project and the Workspace are as they were");
    printf("\nfile manager screen: %d failed\n", failed); return failed != 0;
}
