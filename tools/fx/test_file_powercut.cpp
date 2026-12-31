// Twisted: see test_file_powercut.py
#include "FileOpsWorker.h"
#include "FileRecovery.h"
#include "file_card_stub.h"
extern "C" {
#include "diskio.h"
}
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
using W = FileOpsWorker; using Op = W::OpType; using Act = W::CollisionAction;
using Tree = std::map<std::string, std::vector<uint8_t>>; // folders end in '/'
constexpr uint32_t kSectors = 80000; // 40 MB
struct Write { uint32_t sector; uint8_t data[512]; };
static std::vector<uint8_t> card(kSectors * 512ull);
static std::vector<Write>* log_ = nullptr; // what is written
static long powerFor = -1;                 // sectors until the power goes; -1: it stays
extern "C" DSTATUS disk_initialize(BYTE) { return 0; }
extern "C" DSTATUS disk_status(BYTE) { return 0; }
extern "C" DRESULT disk_read(BYTE, BYTE* to, LBA_t s, UINT n) { if (powerFor == 0) return RES_ERROR; memcpy(to, &card[s * 512ull], n * 512ull); return RES_OK; }
extern "C" DRESULT disk_write(BYTE, const BYTE* from, LBA_t s, UINT n)
{
    for (UINT i = 0; i < n; i++)
    {
        if (powerFor == 0) return RES_ERROR;
        if (powerFor > 0) powerFor--;
        if (log_) { Write w; w.sector = s + i; memcpy(w.data, &card[(s + i) * 512ull], 512); log_->push_back(w); } // the former content, to undo
        memcpy(&card[(s + i) * 512ull], from + i * 512, 512);
    }
    return RES_OK;
}
extern "C" DRESULT disk_ioctl(BYTE, BYTE cmd, void* to)
{
    if (cmd == GET_SECTOR_COUNT) *(LBA_t*)to = kSectors;
    if (cmd == GET_SECTOR_SIZE) *(WORD*)to = 512;
    if (cmd == GET_BLOCK_SIZE) *(DWORD*)to = 1;
    return powerFor == 0 ? RES_ERROR : RES_OK;
}
static void swapBack(std::vector<Write>& l) { for (size_t i = l.size(); i-- > 0;) memcpy(&card[l[i].sector * 512ull], l[i].data, 512); l.clear(); }
static FATFS volume; static FileSystem fs; Manager newFileManager;
static void mount() { fs.dirOpen = false; memset(&volume, 0, sizeof(volume)); if (f_mount(&volume, "", 1) != FR_OK) printf("FAIL mount\n"); }

bool FileSystem::removeDirWithFiles(const char* p) // as SD.cpp delete_node()
{
    std::vector<std::pair<std::string, bool>> in; DIR d; FILINFO i; if (f_opendir(&d, p) != FR_OK) return false;
    FRESULT r; while ((r = f_readdir(&d, &i)) == FR_OK && i.fname[0]) in.push_back({ std::string(p) + "/" + i.fname, (i.fattrib & AM_DIR) != 0 });
    f_closedir(&d); if (r != FR_OK) return false;
    for (auto& [n, sub] : in) if (!(sub ? removeDirWithFiles(n.c_str()) : f_unlink(n.c_str()) == FR_OK)) return false;
    return f_unlink(p) == FR_OK;
}
static std::vector<uint8_t> project(const std::string& where) { std::vector<uint8_t> v(3000, 0x55); snprintf((char*)v.data(), 300, "project %s", where.c_str()); return v; }
void Manager::updateProjectFileMetadata(const char* dir, const char* finalPath)
{
    const std::string file = std::string(dir) + "/project.mt"; if (!fs->exists(file.c_str())) return;
    const auto v = project(finalPath ? finalPath : dir); FileRecovery::replaceFile(fs, file.c_str(), v.data(), v.size());
}
static std::vector<uint8_t> data(size_t n, int seed) { std::vector<uint8_t> v(n); uint32_t r = seed; for (auto& b : v) b = (r = r * 1103515245 + 12345) >> 16; return v; }
static bool put(const std::string& p, const std::vector<uint8_t>& v) { auto [o, h] = fs.openFile(p.c_str(), FileSystem::kWriteCreateNew); if (!o) return false; const bool ok = fs.writeFile(v.data(), v.size(), h) == (int32_t)v.size(); fs.closeFile(h); return ok; }

// The card as it is: every name with its bytes. "": no two names share any data, and every chain is whole
static std::string read(Tree& t)
{
    std::string wrong; std::set<uint32_t> used;
    std::function<void(const std::string&)> walk = [&](const std::string& dir)
    {
        DIR d; FILINFO i; if (f_opendir(&d, dir.c_str()) != FR_OK) { wrong = "can't open " + dir; return; }
        if (!dir.empty() && !used.insert(d.obj.sclust).second) wrong = "shared folder " + dir;
        std::vector<std::pair<std::string, bool>> in; FRESULT r;
        while ((r = f_readdir(&d, &i)) == FR_OK && i.fname[0]) in.push_back({ dir + (dir.empty() ? "" : "/") + i.fname, (i.fattrib & AM_DIR) != 0 });
        if (r != FR_OK) wrong = "can't read folder " + dir;
        f_closedir(&d);
        for (auto& [n, sub] : in)
        {
            if (!wrong.empty()) return;
            if (sub) { t[n + "/"]; walk(n); continue; }
            FIL f; if (f_open(&f, n.c_str(), FA_READ) != FR_OK) { wrong = "can't open " + n; return; }
            std::vector<uint8_t> v(f_size(&f)); UINT got = 0;
            if (f_size(&f)) // the clusters
            {
                std::vector<DWORD> map(600); map[0] = map.size(); f.cltbl = map.data();
                if (f_lseek(&f, CREATE_LINKMAP) != FR_OK) wrong = "broken chain " + n;
                else for (size_t k = 1; map[k]; k += 2) for (DWORD c = 0; c < map[k]; c++) if (!used.insert(map[k + 1] + c).second) wrong = "shared data " + n;
                f.cltbl = nullptr;
            }
            if (f_read(&f, v.data(), v.size(), &got) != FR_OK || got != v.size()) wrong = "can't read " + n;
            f_close(&f); t[n] = v;
        }
    };
    walk(""); return wrong;
}
static auto scratch = std::make_unique<W::ScratchLayout>(); static std::vector<uint8_t> io(W::kCopyIoBufBytes);
static W::State run(Op op, const char* from, const char* to, const std::vector<W::BatchItem>& items, Act act)
{
    W w; w.init(&fs, (uint8_t*)scratch.get(), sizeof(*scratch), io.data()); w.startBatch(op, from, to, items.data(), items.size(), "Projects/Live");
    for (int i = 0; i < 20000 && (w.getState() == W::State::kRunning || w.getState() == W::State::kWaitCollision); i++)
        if (w.getState() == W::State::kWaitCollision) w.resolveCollision(w.isOverwriteOffered() ? act : Act::kAutoRename, true); else w.step();
    return w.getState();
}
static const std::string kLong = "Dread bass loop, 174 bpm (take 12) resampled twice.wav";
static Tree original; static int failed = 0;
static void fill(int padding)
{
    for (const char* d : { "Samples", "Samples/Breaks and loops", "Samples/Breaks and loops/Old ones", "Backup", "Backup/Breaks and loops", "Projects", "Projects/Live", "Projects/Night Drive two", "Projects/Night Drive two/samples", "Backup/Projects", "Backup/Projects/Live", "Workspace" }) f_mkdir(d);
    for (const char* d : { "Samples", "Backup", "Backup/Breaks and loops", "Projects", "Projects/Night Drive two" }) for (int i = 0; i < padding; i++) put(std::string(d) + "/P" + std::to_string(i), data(i * 40, i));
    put("Samples/" + kLong, data(40000, 1)); put("Samples/KICK.WAV", data(1300, 2)); put("Samples/empty one.wav", {});
    put("Samples/Breaks and loops/amen break.wav", data(33000, 3)); put("Samples/Breaks and loops/Old ones/think.wav", data(700, 4));
    put("Backup/" + kLong, data(5000, 5)); put("Backup/KICK.WAV", data(900, 6)); put("Backup/Breaks and loops/amen break.wav", data(2000, 7)); put("Backup/Breaks and loops/mine.wav", data(600, 8));
    put("Projects/Live/project.mt", project("Projects/Live")); put("Backup/Projects/Live/project.mt", project("Backup/Projects/Live")); put("Backup/Projects/Live/s.wav", data(800, 9));
    put("Projects/Night Drive two/project.mt", project("Projects/Night Drive two")); put("Projects/Night Drive two/samples/instrument 01 long name.pti", data(9000, 10)); put("Workspace/project.mt", data(500, 11));
    f_mkdir("Backup/Many"); for (const char* n : { "Night Drive two", "Night Drive two_1", "Night Drive two_3" }) { f_mkdir(("Backup/Many/" + std::string(n)).c_str()); put("Backup/Many/" + std::string(n) + "/project.mt", project("Backup/Many/" + std::string(n))); }
}
// Each target path: complete (as after the whole operation) or as before. Whole folders in "units" count as one
struct Case { const char* name; std::function<bool()> act; std::vector<std::string> units; };
static Tree part(const Tree& t, const std::string& unit) { Tree p; for (auto& i : t) if (i.first == unit || i.first == unit + "/" || i.first.rfind(unit + "/", 0) == 0) p.insert(i); return p; }
static std::string judge(const Tree& now, const Tree& after, const Case& c)
{
    for (auto& i : now) if (i.first.find("TMP") != std::string::npos) return "left over: " + i.first;
    for (auto& u : c.units)
    {
        Tree n = part(now, u), a = part(after, u), b = part(original, u);
        if (n == b || n == a) continue;
        // a project that was moved may still hold its former path (it is opened by its place, not by that)
        auto pathless = [](Tree t) { for (auto& i : t) if (i.first.size() > 10 && i.first.substr(i.first.size() - 10) == "project.mt") i.second.assign(i.second.size(), 0); return t; };
        if (pathless(n) != pathless(a) && pathless(n) != pathless(b)) return "neither old nor new: " + u;
        for (auto& i : n) if (i.first.size() > 10 && i.first.substr(i.first.size() - 10) == "project.mt" && (i.second.size() != 3000 || i.second[2999] != 0x55 || memcmp(i.second.data(), "project ", 8))) return "torn project: " + i.first;
    }
    auto inUnit = [&](const std::string& p) { for (auto& u : c.units) if (p == u || p == u + "/" || p.rfind(u + "/", 0) == 0) return true; return false; };
    // An empty file has no data to know it by: its short name may stay behind, empty
    for (auto& i : now) if (!inUnit(i.first) && !(i.second.empty() && i.first.find("~1.") != std::string::npos) && (!original.count(i.first) || original.at(i.first) != i.second) && !(after.count(i.first) && after.at(i.first) == i.second)) return "changed: " + i.first;
    for (auto& i : original) if (!inUnit(i.first) && !now.count(i.first)) return "gone: " + i.first;
    return "";
}
static std::string lookAndGoOn(const Tree& after, const Case& c)
{
    mount(); Tree t; std::string w = read(t); if (w.empty()) w = judge(t, after, c); if (!w.empty()) return w;
    // then work goes on: new files must not land on anything that is in use
    if (!put("Samples/new one after the power cut.wav", data(60000, 99)) || !put("Backup/new.wav", data(3000, 98))) return "can't write any more";
    mount(); Tree u; w = read(u); if (!w.empty()) return "later: " + w;
    for (auto& i : t) if (!u.count(i.first) || u.at(i.first) != i.second) return "damaged later: " + i.first;
    return "";
}
static W::State backUp(const char* name, const char* to = "Backup", std::string* why = nullptr)
{
    W w; w.init(&fs, (uint8_t*)scratch.get(), sizeof(*scratch), io.data()); W::BatchItem item{}; strcpy(item.name, name); item.isFolder = true;
    w.startBatch(Op::kCopy, "Projects", to, &item, 1, "Projects/Live"); w.numberAll();
    for (int i = 0; i < 20000 && w.getState() == W::State::kRunning; i++) w.step();
    if (why) *why = w.getErrorMessage();
    return w.getState();
}
// TG-005 beyond power cuts: a card that is almost full, a card that fails for a moment, and very many backups
static int backups()
{
    int bad = 0; auto check = [&](bool k, const std::string& what) { bad += !k; printf("%s  %s\n", k ? "ok  " : "FAIL", what.c_str()); };
    std::vector<uint8_t> work(4096);
    for (int format : { FM_FAT32, FM_EXFAT })
    {
        const std::string f = format == FM_FAT32 ? "FAT32: " : "exFAT: "; std::fill(card.begin(), card.end(), 0); const uint32_t cluster = format == FM_EXFAT ? 4096 : 512;
        MKFS_PARM p{ (BYTE)(format | FM_SFD), 1, 1, 512, (DWORD)cluster }; if (f_mkfs("", &p, work.data(), work.size()) != FR_OK) abort(); mount(); fill(2);
        // almost full: every amount of free space from nothing to more than enough
        const char* const name = "Night Drive two"; original.clear(); read(original); const Tree source = part(original, std::string("Projects/") + name);
        std::vector<Write> undo; int refused = 0, whole = 0; std::string wrong, why;
        for (int freeClusters = 0; freeClusters < 60 && wrong.empty(); freeClusters++)
        {
            log_ = &undo; uint64_t bytes = 0; uint32_t c = 0; fs.getFreeSpace(bytes, c); auto [o, h] = fs.openFile("fill", FileSystem::kWriteCreateNew); if (!o) abort();
            FATFS* v; DWORD left; f_getfree("", &left, &v); static std::vector<uint8_t> zero(1 << 20, 0x11); for (uint64_t n = uint64_t(left - freeClusters) * cluster; n;) { const size_t k = std::min<uint64_t>(n, zero.size()); if (fs.writeFile(zero.data(), k, h) != (int32_t)k) abort(); n -= k; } fs.closeFile(h);
            mount(); Tree before; wrong = read(before); const auto r = backUp(name, "Backup", &why); mount(); Tree now; if (wrong.empty()) wrong = read(now);
            const Tree got = part(now, std::string("Backup/") + name); for (auto& i : before) if (!now.count(i.first) || now[i.first] != i.second) wrong = "changed: " + i.first; for (auto& i : now) if (i.first.find("TMP") != std::string::npos) wrong = "left over: " + i.first;
            if (r == W::State::kDone) { whole++; if (got.size() != source.size()) wrong = "said done, but it is not whole"; for (auto& i : source) { const std::string n = "Backup/" + i.first.substr(9); if (!now.count(n) || (n.find("project.mt") == std::string::npos && now[n] != i.second)) wrong = "said done, but differs: " + n; } }
            else { refused++; if (!got.empty() || now.size() != before.size()) wrong = "half a backup"; if (why.find("space") == std::string::npos && why.find("full") == std::string::npos && why != "Can't write on the card" && why != "Create folder failed") wrong = "said " + why; }
            if (!wrong.empty()) wrong += " with " + std::to_string(freeClusters) + " clusters free"; swapBack(undo); mount();
        }
        log_ = nullptr; check(wrong.empty() && refused > 3 && whole > 3, f + "any amount of free space: whole or refused (" + std::to_string(refused) + " refused, " + std::to_string(whole) + " whole) " + wrong);
        // the card fails for a moment, the Tracker goes on without a restart
        log_ = &undo; backUp(name); const long writes = undo.size(); swapBack(undo); mount(); wrong.clear(); long k = 1;
        for (; k < writes && wrong.empty(); k++) { log_ = &undo; powerFor = k; const auto r = backUp(name); powerFor = -1; const auto r2 = backUp(name); mount(); FileRecovery::recover(&fs); Tree now; wrong = read(now); for (auto& i : now) if (i.first.find("TMP") != std::string::npos) wrong = "left over: " + i.first; for (auto& i : original) if (!now.count(i.first) || now[i.first] != i.second) wrong = "changed: " + i.first; int there = 0; for (auto& i : now) if (i.first.rfind(std::string("Backup/") + name, 0) == 0 && i.first.find("/project.mt") != std::string::npos) { there++; const std::string at = i.first.substr(0, i.first.size() - 10); if (!now.count(at + "samples/instrument 01 long name.pti")) wrong = "half: " + at; } if (wrong.empty() && r2 == W::State::kDone && there == 0) wrong = "said done, nothing there"; (void)r; if (!wrong.empty()) wrong += ", failed after " + std::to_string(k); swapBack(undo); mount(); }
        log_ = nullptr; check(wrong.empty(), f + "the card fails at any of " + std::to_string(writes) + " writes, then another backup without a restart: none is half " + wrong);
        // many
        f_mkdir("Many"); bool right = true; for (int i = 0; i < 12; i++) { right &= backUp(name, "Many") == W::State::kDone; right &= fs.exists((std::string("Many/") + name + (i ? "_" + std::to_string(i) : "") + "/project.mt").c_str()); } check(right, f + "12 in a row: the name, then _1 to _11");
        fs.removeDirWithFiles((std::string("Many/") + name).c_str()); fs.removeDirWithFiles((std::string("Many/") + name + "_3").c_str()); backUp(name, "Many"); check(fs.exists((std::string("Many/") + name + "_12").c_str()) && !fs.exists((std::string("Many/") + name + "_3").c_str()) && !fs.exists((std::string("Many/") + name).c_str()), f + "some deleted: the newest still has the highest number");
        const std::string longName = "A project name of 32 characters!"; f_mkdir(("Projects/" + longName).c_str()); put("Projects/" + longName + "/project.mt", project("Projects/" + longName)); right = backUp(longName.c_str(), "Many") == W::State::kDone && backUp(longName.c_str(), "Many") == W::State::kDone && backUp(longName.c_str(), "Many") == W::State::kDone; Tree t; read(t); right &= t.count("Many/" + longName + "/project.mt") && t.count("Many/" + longName.substr(0, 28) + "_1/project.mt") && t.count("Many/" + longName.substr(0, 28) + "_2/project.mt"); check(right && t["Many/" + longName.substr(0, 28) + "_2/project.mt"] == project("Many/" + longName.substr(0, 28) + "_2"), f + "a name of 32 characters: no copy gets a longer one");
        for (int i = 0; i <= 999; i++) f_mkdir((std::string("Many/") + name + (i ? "_" + std::to_string(i) : "")).c_str()); fs.removeDirWithFiles((std::string("Many/") + name + "_500").c_str()); right = backUp(name, "Many") == W::State::kDone && fs.exists((std::string("Many/") + name + "_500/project.mt").c_str()); check(right, f + "up to _999: then what is free"); right = backUp(name, "Many", &why) == W::State::kError && why == "No number left: delete old backups"; check(right, f + "none free: says so"); Tree z; check(read(z).empty(), f + "the card is sound");
    }
    printf("backups: %d failed\n", bad); return bad != 0;
}
int main(int argc, char** argv)
{
    const bool all = argc > 1 && !strcmp(argv[1], "--all"); newFileManager.fs = &fs; setvbuf(stdout, nullptr, _IOLBF, 0);
    const std::string s = "Samples/", b = "Backup/"; std::vector<uint8_t> work(4096);
    W::BatchItem longOne{}; strcpy(longOne.name, kLong.c_str());
    auto ok = [](W::State x) { return x == W::State::kDone; };
    const std::vector<Case> cases = {
        { "copy a file over an older one", [&] { return ok(run(Op::kCopy, "Samples", "Backup", { longOne }, Act::kOverwrite)); }, { b + kLong } },
        { "copy new and existing files", [&] { return ok(run(Op::kCopy, "Samples", "Projects", { longOne, { "KICK.WAV", false }, { "empty one.wav", false } }, Act::kOverwrite)); }, { "Projects/" + kLong } },
        { "copy a project", [&] { return ok(run(Op::kCopy, "Projects", "Backup", { { "Night Drive two", true } }, Act::kOverwrite)); }, { b + "Night Drive two" } },
        { "copy a folder into one that exists", [&] { return ok(run(Op::kCopy, "Samples", "Backup", { { "Breaks and loops", true } }, Act::kOverwrite)); }, { b + "Breaks and loops/Old ones", b + "Breaks and loops/amen break.wav" } },
        { "copy all projects onto a backup", [&] { return ok(run(Op::kCopy, "", "Backup", { { "Projects", true } }, Act::kOverwrite)); }, { b + "Projects/Live_1", b + "Projects/Night Drive two" } },
        { "move a file over an older one", [&] { return ok(run(Op::kMove, "Samples", "Backup", { longOne }, Act::kOverwrite)); }, { b + kLong, s + kLong } },
        { "move a project", [&] { return ok(run(Op::kMove, "Projects", "Backup", { { "Night Drive two", true } }, Act::kOverwrite)); }, { "Projects/Night Drive two", b + "Night Drive two" } },
        { "rename a project", [&] { W w; w.init(&fs, (uint8_t*)scratch.get(), sizeof(*scratch), io.data()); return w.renameItem("Projects/Night Drive two", "Rollers for the long drive home", "Projects/Live") == nullptr; }, { "Projects/Night Drive two", "Projects/Rollers for the long drive home" } },
        { "rename a sample", [&] { W w; w.init(&fs, (uint8_t*)scratch.get(), sizeof(*scratch), io.data()); return w.renameItem((s + kLong).c_str(), "Another quite long name for it.wav", "Projects/Live") == nullptr; }, { s + kLong, s + "Another quite long name for it.wav" } },
        { "back up the open project", [&] { return ok(backUp("Live")); }, { b + "Live" } },
        { "back up again, with one of them deleted", [&] { return ok(backUp("Night Drive two", "Backup/Many")); }, { b + "Many/Night Drive two_4" } },
        { "delete a project", [&] { return ok(run(Op::kDelete, "Projects", nullptr, { { "Night Drive two", true } }, Act::kSkip)); }, { "Projects/Night Drive two" } },
    };
    if (argc > 1 && !strcmp(argv[1], "--backup")) return backups();
    long cuts = 0, again = 0;
    for (int format : { FM_FAT32, FM_EXFAT }) for (const auto& c : cases)
    {
        std::string wrong; long n = 0;
        for (int padding = 0; padding < 16 && wrong.empty(); padding += all ? 1 : 3)
        {
            log_ = nullptr; powerFor = -1; std::fill(card.begin(), card.end(), 0);
            MKFS_PARM p{ (BYTE)(format | FM_SFD), 1, 1, 512, (DWORD)(format == FM_EXFAT ? 4096 : 512) };
            if (f_mkfs("", &p, work.data(), work.size()) != FR_OK) { wrong = "mkfs"; break; }
            mount(); fill(padding); mount(); original.clear(); wrong = read(original); if (!wrong.empty()) break;
            std::vector<Write> undo, undo2; log_ = &undo;
            if (!c.act()) { wrong = "not done"; break; }
            const long writes = undo.size(); mount(); Tree after; wrong = read(after); if (!wrong.empty()) break;
            for (auto& i : after) if (i.first.find("TMP") != std::string::npos) wrong = "left over: " + i.first;
            for (auto& i : original) if (!after.count(i.first)) { bool unit = false; for (auto& u : c.units) unit |= i.first.rfind(u, 0) == 0; if (!unit) wrong = "gone: " + i.first; }
            bool did = false; for (auto& u : c.units) did |= part(after, u) != part(original, u);
            if (!did) wrong = "nothing done";
            swapBack(undo);
            for (long k = 1; k < writes && wrong.empty(); k++, cuts++)
            {
                mount(); powerFor = k; c.act(); powerFor = -1; // the power goes
                const size_t mark = undo.size(); mount(); FileRecovery::recover(&fs); const long restart = undo.size() - mark;
                wrong = lookAndGoOn(after, c);
                if (!wrong.empty()) { wrong += " (cut after " + std::to_string(k) + " of " + std::to_string(writes) + ", padding " + std::to_string(padding) + ")"; }
                // and once more, during the start itself
                for (long j = 1; j < restart && wrong.empty(); j++, again++)
                {
                    while (undo.size() > mark) { memcpy(&card[undo.back().sector * 512ull], undo.back().data, 512); undo.pop_back(); }
                    mount(); powerFor = j; FileRecovery::recover(&fs); powerFor = -1; mount(); FileRecovery::recover(&fs);
                    wrong = lookAndGoOn(after, c); if (!wrong.empty()) wrong += " (cut after " + std::to_string(k) + ", start cut after " + std::to_string(j) + ", padding " + std::to_string(padding) + ")";
                }
                swapBack(undo); n++;
            }
        }
        failed += !wrong.empty(); printf("%s  %-6s %s: %ld cuts%s%s\n", wrong.empty() ? "ok  " : "FAIL", format == FM_FAT32 ? "FAT32" : "exFAT", c.name, n, wrong.empty() ? "" : ": ", wrong.c_str());
    }
    printf("\npower cuts: %ld, and %ld more during the next start; %d failed\n", cuts, again, failed); return failed != 0;
}
