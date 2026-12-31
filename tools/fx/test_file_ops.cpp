// Twisted: see test_file_ops.py
#include "FileOpsWorker.h"
#include "FileRecovery.h"
#include "file_ops_stub.h"
#include <memory>
Manager newFileManager;
bool FileSystem::rename(const char* a, const char* b)
{
    const std::string x = c(a), y = c(b);
    if (!works() || !exists(a) || exists(b)) return false;
    if (files.count(x)) { files[y] = files[x]; files.erase(x); return true; }
    decltype(files) f; decltype(dirs) g;
    for (auto& i : files) f[i.first.rfind(x + "/", 0) == 0 ? y + i.first.substr(x.size()) : i.first] = i.second;
    for (auto& i : dirs) g[i.first == x || i.first.rfind(x + "/", 0) == 0 ? y + i.first.substr(x.size()) : i.first];
    files = f; dirs = g; return true;
}
bool FileSystem::removeDirWithFiles(const char* p)
{
    const std::string x = c(p); if (!dirs.count(x)) return false;
    for (auto i = files.begin(); i != files.end();) if (i->first.rfind(x + "/", 0) == 0) { if (!works()) return false; i = files.erase(i); } else ++i;
    for (auto i = dirs.begin(); i != dirs.end();) i = i->first == x || i->first.rfind(x + "/", 0) == 0 ? dirs.erase(i) : std::next(i);
    return true;
}
std::tuple<bool, FileSystem::FileHandle> FileSystem::openFile(const char* p, FileOpenMode m)
{
    if (!works() || (m == kRead ? !files.count(c(p)) : m == kWriteCreateNew && exists(p))) return { false, nullptr };
    if (m != kRead) files[c(p)];
    open++; return { true, new Open{ c(p), 0 } };
}
int32_t FileSystem::readFile(void* to, size_t n, FileHandle h)
{
    auto& f = files[h->name]; if (!works()) { n /= 3; if (calls % 2) return -1; } // an error, or a part
    n = std::min(n, f.size() - h->at); if (n) memcpy(to, f.data() + h->at, n); h->at += n; return n;
}
int32_t FileSystem::writeFile(const void* from, size_t n, FileHandle h)
{
    if (!works()) n /= 2;
    n = std::min(n, room > used() ? room - used() : 0); auto& f = files[h->name];
    f.resize(std::max(f.size(), h->at + n));
    if (n) memcpy(f.data() + h->at, from, n);
    h->at += n; return n;
}
bool FileSystem::nesDir_open(const char* p)
{
    list.clear(); at = 0; if (!works() || !dirs.count(c(p))) return false;
    const std::string x = c(p) + "/"; list.push_back({ ".", true, 0 }); list.push_back({ "..", true, 0 });
    for (auto& i : dirs) if (i.first.rfind(x, 0) == 0 && i.first.find('/', x.size()) == std::string::npos) list.push_back({ i.first.substr(x.size()), true, 0 });
    for (auto& i : files) if (i.first.rfind(x, 0) == 0 && i.first.find('/', x.size()) == std::string::npos) list.push_back({ i.first.substr(x.size()), false, i.second.size() });
    return true;
}
bool FileSystem::nesDir_readItem(char* name, uint8_t* d, uint8_t* h, uint32_t* s)
{
    if (at >= list.size()) return false;
    auto& [n, dir, size] = list[at++]; strcpy(name, n.c_str()); *d = dir; *h = 0; *s = size; return true;
}
static int failed = 0;
static void check(bool ok, const char* what) { failed += !ok; printf("%s  %s\n", ok ? "ok  " : "FAIL", what); }
using W = FileOpsWorker; using Op = W::OpType; using Act = W::CollisionAction;
static auto scratch = std::make_unique<W::ScratchLayout>(); static std::vector<uint8_t> io(W::kCopyIoBufBytes);
static W::State run(FileSystem& fs, Op op, const char* from, const char* to, std::vector<W::BatchItem> items, Act act = Act::kCancel, int cancelAt = -1)
{
    W w; w.init(&fs, (uint8_t*)scratch.get(), sizeof(*scratch), io.data()); w.startBatch(op, from, to, items.data(), items.size(), "Projects/Live");
    for (int i = 0; i < 20000 && (w.getState() == W::State::kRunning || w.getState() == W::State::kWaitCollision); i++)
    {
        if (i == cancelAt) w.cancel();
        else if (w.getState() == W::State::kWaitCollision) w.resolveCollision(act, true);
        else w.step();
    }
    const auto s = w.getState(); w.reset(); return s;
}
static std::vector<uint8_t> data(size_t n, int seed) { std::vector<uint8_t> v(n); uint32_t r = seed; for (auto& b : v) b = (r = r * 1103515245 + 12345) >> 16; return v; }
static FileSystem make()
{
    FileSystem f; for (const char* d : { "samples", "samples/breaks", "samples/breaks/old", "samples/empty", "backup", "backup/breaks", "projects", "projects/live", "workspace" }) f.dirs[d];
    f.files["samples/kick.wav"] = data(100000, 1); f.files["samples/zero.wav"] = {}; f.files["samples/exact.wav"] = data(65536, 2);
    f.files["samples/breaks/amen.wav"] = data(70000, 3); f.files["samples/breaks/old/think.wav"] = data(33000, 4);
    f.files["backup/kick.wav"] = data(5000, 5); f.files["backup/breaks/amen.wav"] = data(400, 6); f.files["backup/breaks/mine.wav"] = data(300, 7);
    f.files["projects/live/project.mt"] = data(10, 8); f.files["workspace/project.mt"] = data(10, 9); return f;
}
static bool clean(const FileSystem& f) { for (auto& i : f.files) if (i.first.find(".tmp") != std::string::npos) return false; return f.open == 0; }
int main()
{
    const std::vector<W::BatchItem> all = { { "kick.wav", false }, { "zero.wav", false }, { "exact.wav", false }, { "breaks", true }, { "empty", true } };
    const auto was = make();
    { auto f = make(); const bool ok = run(f, Op::kCopy, "/Samples", "/Backup", all, Act::kOverwrite) == W::State::kDone;
      bool same = ok && clean(f); for (auto& i : was.files) if (i.first.rfind("samples/", 0) == 0) same &= f.files.at(i.first) == i.second && f.files.at("backup" + i.first.substr(7)) == i.second;
      check(same && f.files.at("backup/breaks/mine.wav") == was.files.at("backup/breaks/mine.wav") && f.dirs.count("backup/empty"), "copy files and folders over older ones: every byte, folders are merged"); }
    { auto f = make(); check(run(f, Op::kCopy, "Samples", "Backup", all, Act::kSkip) == W::State::kDone && f.files.at("backup/kick.wav") == was.files.at("backup/kick.wav") && f.files.at("backup/breaks/amen.wav") == was.files.at("backup/breaks/amen.wav") && clean(f), "copy, Skip: what was there stays"); }
    { auto f = make(); check(run(f, Op::kCopy, "Samples", "Backup", all, Act::kAutoRename) == W::State::kDone && f.files.at("backup/kick_1.wav") == was.files.at("samples/kick.wav") && f.files.at("backup/breaks_1/old/think.wav") == was.files.at("samples/breaks/old/think.wav"), "copy, Rename: both stay"); }
    // whatever call fails: each target is the old or the new file, whole; each source is as it was
    auto whole = [&](const FileSystem& f) { bool ok = clean(f); for (auto& i : was.files) { if (i.first.rfind("samples/", 0) == 0) ok &= f.files.count(i.first) && f.files.at(i.first) == i.second; }
        for (auto& i : f.files) if (i.first.rfind("backup/", 0) == 0) { const std::string s = "samples" + i.first.substr(6); ok &= (was.files.count(i.first) && i.second == was.files.at(i.first)) || (was.files.count(s) && i.second == was.files.at(s)); }
        for (auto& i : was.files) ok &= f.files.count(i.first) == 1;
        return ok; };
    bool ok = true; int stops = 0;
    for (int k = 0; k < 400; k++) { auto f = make(); f.failAt = k; const auto s = run(f, Op::kCopy, "Samples", "Backup", all, Act::kOverwrite); f.failAt = -1;
        FileRecovery::recover(&f); // the next start
        bool good = f.open == 0 && whole(f);
        if (s == W::State::kDone) { for (auto& i : was.files) if (i.first.rfind("samples/", 0) == 0) good &= f.files.count("backup" + i.first.substr(7)) && f.files.at("backup" + i.first.substr(7)) == i.second; } else stops++;
        ok &= good; }
    check(ok && stops > 30, "copy, the card dies at any call, next start: every file whole, nothing unfinished left; never called done when it isn't");
    ok = true; for (size_t room = 0; room < 700000; room += 9973) { auto f = make(); f.room = f.used() + room; f.asks = room / 9973 % 2; run(f, Op::kCopy, "Samples", "Backup", all, Act::kOverwrite); ok &= whole(f); if (f.asks && room < 260000) ok &= f.files == was.files; }
    check(ok, "copy, the card is full at any point: every old file is still there, whole; nothing unfinished is left");
    ok = true; for (int k = 0; k < 120; k++) { auto f = make(); run(f, Op::kCopy, "Samples", "Backup", all, Act::kOverwrite, k); ok &= whole(f); }
    check(ok, "copy, Cancel at any step: the same");
    { auto f = make(); check(run(f, Op::kMove, "Samples", "Backup", { { "kick.wav", false } }, Act::kOverwrite) == W::State::kDone && !f.files.count("samples/kick.wav") && f.files.at("backup/kick.wav") == was.files.at("samples/kick.wav") && clean(f), "move a file over an older one"); }
    { auto f = make(); const bool waits = run(f, Op::kMove, "Samples", "Backup", { { "breaks", true } }, Act::kOverwrite) == W::State::kWaitCollision && f.files == was.files; f = make();
      check(waits && run(f, Op::kMove, "Samples", "Backup", { { "breaks", true } }, Act::kAutoRename) == W::State::kDone && f.files.at("backup/breaks_1/amen.wav") == was.files.at("samples/breaks/amen.wav") && f.files.at("backup/breaks/mine.wav") == was.files.at("backup/breaks/mine.wav") && clean(f), "move a folder onto one with files in it: never replaced, both stay"); }
    ok = true; for (int k = 0; k < 20; k++) { auto f = make(); f.failAt = k; run(f, Op::kMove, "Samples", "Backup", { { "kick.wav", false }, { "breaks", true } }, Act::kAutoRename); f.failAt = -1; FileRecovery::recover(&f); ok &= clean(f);
        for (const char* n : { "kick.wav", "breaks/amen.wav", "breaks/old/think.wav" }) { const std::string a = std::string("samples/") + n, m = n, b = m == "kick.wav" ? "backup/kick_1.wav" : "backup/breaks_1" + m.substr(6); ok &= (f.files.count(a) && f.files.at(a) == was.files.at(a)) || (f.files.count(b) && f.files.at(b) == was.files.at(a)); } }
    check(ok, "move, the card dies at any call: every moved file exists, whole, in one of the two places");
    { auto f = make(); const auto a = run(f, Op::kDelete, "", nullptr, { { "Workspace", true }, { "Projects", true } }), b = run(f, Op::kDelete, "Projects", nullptr, { { "Live", true } }), c = run(f, Op::kMove, "Projects", "Backup", { { "Live", true } }), e = run(f, Op::kCopy, "Samples", "Workspace", { { "kick.wav", false } }), g = run(f, Op::kCopy, "Samples", "Samples/Breaks", { { "breaks", true } });
      check(a == W::State::kDone && b == W::State::kDone && c == W::State::kError && e == W::State::kError && g == W::State::kError && f.files == was.files, "the open project, the Workspace, a folder into itself: protected"); }
    { auto f = make(); const auto b = run(f, Op::kDelete, "Projects/", nullptr, { { "/Live", true } }), b2 = run(f, Op::kDelete, "/Projects//Live/", nullptr, { { "project.mt", false } }), c = run(f, Op::kMove, "Projects//", "Backup", { { "/Live", true } }), e = run(f, Op::kMove, "Samples/", "Samples//Breaks", { { "breaks", true } }), g = run(f, Op::kCopy, "Samples", "/Samples//Breaks/", { { "breaks", true } }); (void)b; (void)b2;
      check(c == W::State::kError && e == W::State::kError && g == W::State::kError && f.files == was.files, "the same with the double slashes of the panes (TWP-087)"); }
    { auto f = make(); check(run(f, Op::kDelete, "Samples", nullptr, { { "breaks", true }, { "kick.wav", false } }) == W::State::kDone && !f.dirs.count("samples/breaks") && f.files.count("samples/exact.wav") && f.files.count("backup/kick.wav"), "delete: what was chosen, nothing else"); }
    { auto f = make(); check(run(f, Op::kCopy, "Samples", "Samples", { { "kick.wav", false } }) == W::State::kDone && f.files.at("samples/kick_1.wav") == was.files.at("samples/kick.wav"), "copy in the same folder: a second one"); }
    printf("\nfile operations: %d failed\n", failed); return failed != 0;
}
