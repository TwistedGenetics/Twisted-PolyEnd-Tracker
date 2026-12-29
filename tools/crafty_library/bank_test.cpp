// Twisted (TWP-F02): host test of CraftyBanks.cpp (the firmware's bank code) on a mock SD card in a host folder.
//   bank_test <library Banks folder> <scratch folder>
// Checks: every library bank passes; damaged banks of every kind are refused; Save As appends; Export and copy;
// and power lost at every step of a write: after recover(), the bank is the old one or the new one, never damaged.
// Version 2 (TWP-074): presets with wavetable files, and finding the files again on the same and on other cards.
#include "CraftyBanks.h"
#include "CraftyTableRefs.h"
#include "CraftyTables.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

using namespace crafty_banks;

static int g_fail = 0;
#define EXPECT(c, ...)                                                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            g_fail++;                                                                                                  \
            std::printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                           \
            std::printf(__VA_ARGS__);                                                                                  \
            std::printf("\n");                                                                                         \
        }                                                                                                              \
    } while (0)

// the SD card: a host folder. Writes can be made to stop at the n-th change (power lost): that change is half done
// (a write writes half its bytes) and nothing after it happens.
class MockFs : public FileSystem
{
  public:
    std::string root;
    long ops = 0, stopAt = -1; // changes so far; the change at which the power goes (-1: never)
    explicit MockFs(std::string r) : root(std::move(r)) {}
    std::string P(const char* p) const { return root + p; }
    bool dead() const { return stopAt >= 0 && ops > stopAt; }
    bool change() // false: this change does not happen
    {
        ops++;
        return !dead();
    }
    struct H
    {
        FILE* f;
    };

    bool exists(const char* path) override
    {
        struct stat st;
        return stat(P(path).c_str(), &st) == 0;
    }
    bool rename(const char* a, const char* b) override
    {
        if (!change() || exists(b)) // FatFs: no rename onto an existing name
            return false;
        return ::rename(P(a).c_str(), P(b).c_str()) == 0;
    }
    bool mkdir(uint8_t, const char* path, bool) override { return change() && ::mkdir(P(path).c_str(), 0777) == 0; }
    bool remove(const char* path) override { return change() && ::remove(P(path).c_str()) == 0; }
    size_t getFileSize(const char* path) override
    {
        struct stat st;
        return stat(P(path).c_str(), &st) == 0 ? st.st_size : 0;
    }
    size_t getFileSize(FileHandle h) override
    {
        FILE* f = static_cast<H*>(h)->f;
        long at = ftell(f);
        fseek(f, 0, SEEK_END);
        long n = ftell(f);
        fseek(f, at, SEEK_SET);
        return n;
    }
    std::tuple<bool, FileHandle> openFile(const char* path, FileOpenMode mode, FileHandle*) override
    {
        if (mode != kRead && !change())
            return { false, nullptr };
        FILE* f = fopen(P(path).c_str(), mode == kRead ? "rb" : mode == kWriteCreateNew ? "w+b" : "r+b");
        if (!f)
            return { false, nullptr };
        return { true, new H{ f } };
    }
    int32_t readFile(void* b, size_t n, FileHandle h) override { return fread(b, 1, n, static_cast<H*>(h)->f); }
    int32_t writeFile(const void* b, size_t n, FileHandle h) override
    {
        const bool ok = change();
        if (!ok && ops - 1 != stopAt)
            return -1;
        const size_t w = ok ? n : n / 2; // the change the power stops: half written
        fwrite(b, 1, w, static_cast<H*>(h)->f);
        return ok ? static_cast<int32_t>(n) : -1;
    }
    bool seekFile(uint32_t pos, FileHandle h) override { return fseek(static_cast<H*>(h)->f, pos, SEEK_SET) == 0; }
    void closeFile(FileHandle h, bool) override
    {
        fclose(static_cast<H*>(h)->f);
        delete static_cast<H*>(h);
    }
    void listDirContents(const char* dir, DirContentType, std::function<bool(const char*)> filter, char* names,
                         int namesSize, int, int& count, char** list) override
    {
        DIR* d = opendir(P(dir).c_str());
        int n = 0, used = 0;
        if (d)
        {
            while (dirent* e = readdir(d))
            {
                if (e->d_name[0] == '.' || e->d_type != DT_REG || (filter && !filter(e->d_name)) || n >= count)
                    continue;
                const int len = std::strlen(e->d_name) + 1;
                if (used + len > namesSize)
                    break;
                std::memcpy(names + used, e->d_name, len);
                list[n++] = names + used;
                used += len;
            }
            closedir(d);
        }
        count = n;
    }
    // the rest are not used by CraftyBanks
    bool isSdCardInserted() override { return true; }
    void setMountEventCallback(CardStateChangeCallback) override {}
    bool remount() override { return {}; }
    bool removeDirWithFiles(const char*) override { return {}; }
    bool removeOnlyDirFiles(const char*) override { return {}; }
    bool isSameData(const char*, const char*) override { return false; }
    bool dropName(const char*) override { return false; }
    bool getFreeSpace(uint64_t&, uint32_t&) override { return false; }
    size_t getFileAvailable(FileHandle) override { return {}; }
    bool seekFileCur(int, FileHandle) override { return {}; }
    void endFile(FileHandle) override {}
    bool isFileOpen(FileHandle) override { return {}; }
    bool enableFastSeek(FileHandle, uint32_t*, uint32_t, uint32_t*, uint32_t*) override { return {}; }
    bool readSectorsAsync(uint8_t*, uint32_t, uint32_t) override { return {}; }
    bool pollAsyncRead(bool*) override { return {}; }
    bool waitAsyncRead() override { return {}; }
    bool isAsyncReadBusy() override { return {}; }
    int createInstrumentsList(const char*, char**, uint8_t, uint32_t*) override { return {}; }
    int countContainedFiles(const char*) override { return {}; }
    int createFilesList(const char*, uint16_t, char**, uint16_t, uint16_t, enListFileFilter, uint16_t, uint16_t,
                        enListFileFilter, uint32_t*) override
    {
        return {};
    }
    int readNbFiles(const char*) override { return {}; }
    DIR* nes = nullptr;
    bool nesDir_open(const char* p) override { return (nes = opendir(P(p).c_str())) != nullptr; }
    bool nesDir_readItem(char* name, uint8_t* isDir, uint8_t* hid, uint32_t* size) override
    {
        dirent* e = readdir(nes);
        if (!e)
            return false;
        std::strcpy(name, e->d_name);
        *isDir = e->d_type == DT_DIR;
        *hid = e->d_name[0] == '.';
        *size = 0;
        return true;
    }
    void nesDir_close() override { closedir(nes); }
};

static std::vector<uint8_t> slurp(const std::string& p)
{
    std::vector<uint8_t> v;
    if (FILE* f = fopen(p.c_str(), "rb"))
    {
        uint8_t b[4096];
        size_t n;
        while ((n = fread(b, 1, sizeof b, f)) > 0)
            v.insert(v.end(), b, b + n);
        fclose(f);
    }
    return v;
}
static void spit(const std::string& p, const std::vector<uint8_t>& v)
{
    FILE* f = fopen(p.c_str(), "wb");
    fwrite(v.data(), 1, v.size(), f);
    fclose(f);
}
static void restamp(std::vector<uint8_t>& v) // the CRC of damaged entries, so a later check is what fails
{
    const uint32_t c = crc32(v.data() + kHeaderBytes, v.size() - kHeaderBytes);
    std::memcpy(v.data() + 52, &c, 4);
}
static void wipe(const std::string& dir)
{
    std::string cmd = "rm -rf '" + dir + "' && mkdir -p '" + dir + "'";
    if (system(cmd.c_str()) != 0)
        std::exit(2);
}

static Entry anEntry(const char* name, int base, uint8_t cut)
{
    Entry e{};
    cr_patch_init(&e.patch, name);
    e.patch.p[CR_CUT] = cut;
    e.base = static_cast<uint8_t>(base);
    return e;
}

// a card with these wavetables, listed as the firmware does at its start (the index is read and written)
static void makeWav(const std::string& scratch, const char* rel, int bytes, int seed)
{
    const std::string p = scratch + "/Crafty/Wavetables/" + rel;
    if (system(("mkdir -p \"" + p.substr(0, p.rfind('/')) + "\"").c_str()) != 0)
        std::exit(2);
    std::vector<uint8_t> v(bytes);
    uint32_t x = seed * 2654435761u + 1;
    for (auto& b : v)
    {
        x ^= x << 13, x ^= x >> 17, x ^= x << 5;
        b = static_cast<uint8_t>(x);
    }
    spit(p, v);
}
void restartTables(); // table_restart.cpp: CraftyTables.cpp as after a power cycle
static void boot(MockFs& fs)
{
    restartTables();
    twisted_tables::requestScan();
    for (int i = 0; i < 10000 && !twisted_tables::known(); i++)
        twisted_tables::service(&fs);
}

static void tableTests(const std::string& scratch)
{
    using namespace crafty_library;
    wipe(scratch);
    MockFs fs(scratch);
    makeFolders(&fs);
    const int kBig = 2 * 1024 * 1024 + 44;
    makeWav(scratch, "Basses/Growl.wav", kBig, 1);
    makeWav(scratch, "Pads/Air.wav", 5000, 2);
    makeWav(scratch, "Other/Growl.wav", kBig, 3); // the same name and size, other content
    const std::string longDir = std::string(90, 'L') + "/" + std::string(90, 'M');
    makeWav(scratch, (longDir + "/Deep.wav").c_str(), 100, 4);

    // before the card is listed: said, never guessed
    restartTables();
    TableRef r;
    EXPECT(tableRefOf(&fs, 1, r) == TableFit::kNotRead && !r.used(), "save before the listing");
    boot(fs);
    const int growl = twisted_tables::idOf("Basses/Growl.wav"), air = twisted_tables::idOf("pads/AIR.wav");
    EXPECT(growl > 0 && air > 0 && twisted_tables::idOf("Nope.wav") == 0, "ids %d %d", growl, air);

    // saving: nothing, both, a path too long, a number with no file
    TableRefs refs{}, none{};
    EXPECT(tableRefOf(&fs, 0, r) == TableFit::kNone && !r.used(), "no file");
    EXPECT(tableRefOf(&fs, growl, refs.t[0]) == TableFit::kSame, "keep 1");
    EXPECT(tableRefOf(&fs, air, refs.t[1]) == TableFit::kSame, "keep 2");
    EXPECT(tableRefOf(&fs, twisted_tables::idOf((longDir + "/Deep.wav").c_str()), r) == TableFit::kTooLong && !r.used(), "long");
    EXPECT(tableRefOf(&fs, 3999, r) == TableFit::kMissing && !r.used(), "no such number");

    // a version 1 bank becomes version 2 with the first such preset; its presets do not change
    Entry a = anEntry("PLAIN", 3, 40), b = anEntry("TABLES", 5, 90), c = anEntry("ONE", 0, 1);
    Header h;
    EXPECT(append(&fs, kMyPresets, "My Presets", a, 1234, &none) == Status::kOk, "plain");
    EXPECT(check(&fs, kMyPresets, &h) == Status::kOk && h.version == 1 && h.entryBytes == 144, "still version 1");
    spit(scratch + "/v1.crbank", slurp(scratch + kMyPresets));
    EXPECT(append(&fs, kMyPresets, "My Presets", b, 1234, &refs) == Status::kOk, "with files");
    EXPECT(check(&fs, kMyPresets, &h) == Status::kOk && h.version == 2 && h.entryBytes == 512 && h.count == 2, "version 2");
    TableRefs only2 = refs;
    only2.t[0] = TableRef{};
    EXPECT(append(&fs, kMyPresets, "My Presets", c, 1234, &only2) == Status::kOk, "one file");
    Entry e;
    TableRefs g;
    EXPECT(readEntry(&fs, kMyPresets, 0, e, &g) == Status::kOk && !std::memcmp(&e, &a, sizeof e) && !g.any(), "plain, as it was");
    EXPECT(readEntry(&fs, kMyPresets, 1, e, &g) == Status::kOk && !std::memcmp(&e, &b, sizeof e) && !std::memcmp(&g, &refs, sizeof g), "both files");
    EXPECT(readEntry(&fs, kMyPresets, 2, e, &g) == Status::kOk && !g.t[0].used() && !std::memcmp(&g.t[1], &refs.t[1], sizeof r), "one file reads");
    char names[4][13];
    EXPECT(readNames(&fs, kMyPresets, 0, 4, names) == 3 && !std::strcmp(names[1], "TABLES"), "names");

    // export: version 2 only where there is a file; a copied bank is the same bytes
    EXPECT(writeOne(&fs, "/Crafty/Banks/Export/t.crbank", "T", b, &refs) == Status::kOk && check(&fs, "/Crafty/Banks/Export/t.crbank", &h) == Status::kOk && h.version == 2, "export with files");
    EXPECT(writeOne(&fs, "/Crafty/Banks/Export/p.crbank", "P", a, &none) == Status::kOk && check(&fs, "/Crafty/Banks/Export/p.crbank", &h) == Status::kOk && h.version == 1, "export without");
    EXPECT(copyBank(&fs, kMyPresets, "/Crafty/Banks/User/copy.crbank") == Status::kOk && slurp(scratch + "/Crafty/Banks/User/copy.crbank") == slurp(scratch + kMyPresets), "copy is identical");

    // damage to a reference is refused, and nothing is written over
    const std::vector<uint8_t> good = slurp(scratch + kMyPresets);
    const size_t at = kHeaderBytes + 512 + 144; // preset 2, Table 1
    struct { const char* what; void (*damage)(std::vector<uint8_t>&, size_t); Status want; } bad[] = {
        { "a path byte", [](auto& v, size_t o) { v[o + 2] ^= 1; }, Status::kBadCrc },
        { "leaves the folder", [](auto& v, size_t o) { std::memcpy(&v[o], "../x", 4); restamp(v); }, Status::kBadEntry },
        { "absolute", [](auto& v, size_t o) { v[o] = '/'; restamp(v); }, Status::kBadEntry },
        { "up in the middle", [](auto& v, size_t o) { std::memcpy(&v[o], "a/../x", 6); restamp(v); }, Status::kBadEntry },
        { "not terminated", [](auto& v, size_t o) { std::memset(&v[o], 'a', kTablePath); restamp(v); }, Status::kBadEntry },
        { "after the end", [](auto& v, size_t o) { v[o + 100] = 'z'; restamp(v); }, Status::kBadEntry },
        { "no size", [](auto& v, size_t o) { std::memset(&v[o + kTablePath], 0, 4); restamp(v); }, Status::kBadEntry },
        { "reserved", [](auto& v, size_t o) { v[o + 183] = 1; restamp(v); }, Status::kBadEntry },
        { "version 1 said", [](auto& v, size_t) { v[4] = 1; }, Status::kBadHeader },
        { "version 3", [](auto& v, size_t) { v[4] = 3; }, Status::kBadHeader },
        { "short", [](auto& v, size_t) { v.resize(v.size() - 144); }, Status::kBadSize },
    };
    for (auto& d : bad)
    {
        std::vector<uint8_t> v = good;
        d.damage(v, at);
        spit(scratch + "/bad.crbank", v);
        const Status s = check(&fs, "/bad.crbank", nullptr);
        Entry n = anEntry("NEW", 0, 1);
        EXPECT(s == d.want, "damage '%s': %s", d.what, statusText(s));
        EXPECT(append(&fs, "/bad.crbank", "x", n, 7, &refs) == s && slurp(scratch + "/bad.crbank") == v, "'%s' written over", d.what);
    }
    fs.remove("/bad.crbank");

    int id = -1;
    // the same card, and the same after a restart
    EXPECT(tableIdOf(&fs, refs.t[0], id) == TableFit::kSame && id == growl, "same card");
    boot(fs);
    EXPECT(tableIdOf(&fs, refs.t[0], id) == TableFit::kSame && id == growl, "after a restart");
    EXPECT(tableIdOf(&fs, TableRef{}, id) == TableFit::kNone && id == 0, "none");
    EXPECT(tableNames(refs.t[0], growl) && !tableNames(refs.t[0], air) && !tableNames(refs.t[0], 0) && tableNames(TableRef{}, 0) && !tableNames(TableRef{}, air), "names");

    const auto card = [&](const char* what, std::initializer_list<std::tuple<const char*, int, int>> files, TableFit want, const char* plays)
    {
        if (system(("rm -rf '" + scratch + "/Crafty/Wavetables' '" + scratch + "/Crafty/TableIndex.txt'").c_str()) != 0)
            std::exit(2);
        makeWav(scratch, "0 First/Zzz.wav", 64, 77); // other numbers than on the first card
        for (auto& [p, n, seed] : files)
            makeWav(scratch, p, n, seed);
        boot(fs);
        int got = -1;
        const TableFit f = tableIdOf(&fs, refs.t[0], got);
        const char* p = twisted_tables::path(got);
        EXPECT(f == want, "%s: %d, wanted %d", what, (int)f, (int)want);
        EXPECT(plays ? (p && (*plays == '*' || !std::strcmp(p, plays))) : got == 0, "%s: plays %s", what, p ? p : "the bank");
    };
    card("another card", { { "A/A.wav", 10, 9 }, { "Basses/Growl.wav", kBig, 1 } }, TableFit::kSame, "Basses/Growl.wav");
    card("another case", { { "BASSES/growl.WAV", kBig, 1 } }, TableFit::kSame, "BASSES/growl.WAV");
    card("moved", { { "Mine/Growl.wav", kBig, 1 }, { "Other/Growl.wav", kBig, 3 } }, TableFit::kMoved, "Mine/Growl.wav");
    card("moved, another in its place", { { "Basses/Growl.wav", kBig, 3 }, { "Mine/Growl.wav", kBig, 1 } }, TableFit::kMoved, "Mine/Growl.wav");
    card("replaced, same size", { { "Basses/Growl.wav", kBig, 3 } }, TableFit::kChanged, "Basses/Growl.wav");
    card("replaced, other size", { { "Basses/Growl.wav", 4000, 1 } }, TableFit::kChanged, "Basses/Growl.wav");
    card("two copies", { { "M/Growl.wav", kBig, 1 }, { "N/Growl.wav", kBig, 1 } }, TableFit::kAmbiguous, "*");
    card("missing", { { "Other/Growl.wav", kBig, 3 } }, TableFit::kMissing, nullptr);
    card("empty file", { { "Basses/Growl.wav", 0, 1 } }, TableFit::kMissing, nullptr);
    // taken away after the listing
    card("there", { { "Basses/Growl.wav", kBig, 1 } }, TableFit::kSame, "Basses/Growl.wav");
    fs.remove("/Crafty/Wavetables/Basses/Growl.wav");
    EXPECT(tableIdOf(&fs, refs.t[0], id) == TableFit::kMissing && id == 0, "gone since");
    // for the other readers (run_bank_tests.sh): the banks, and the card they belong to
    makeWav(scratch, "Basses/Growl.wav", kBig, 1);
    makeWav(scratch, "Pads/Air.wav", 5000, 2);
    std::printf("wavetable files: done\n");
}

int main(int argc, char** argv)
{
    if (argc < 3)
    {
        std::printf("bank_test <library Banks folder> <scratch folder>\n");
        return 2;
    }
    const std::string lib = argv[1], scratch = argv[2];

    // 1. the library: every bank passes, every entry reads, names read
    {
        MockFs fs(lib);
        char buf[8192];
        char* paths[64];
        const int n = listBanks(&fs, "", buf, sizeof buf, paths, 64);
        EXPECT(n == 10, "library banks %d", n);
        int total = 0;
        for (int i = 0; i < n; i++)
        {
            Header h;
            const Status s = check(&fs, paths[i], &h);
            EXPECT(s == Status::kOk, "%s: %s", paths[i], statusText(s));
            if (s != Status::kOk)
                continue;
            for (int k = 0; k < h.count; k++)
            {
                Entry e;
                EXPECT(readEntry(&fs, paths[i], k, e) == Status::kOk, "%s #%d", paths[i], k);
                EXPECT((e.id >> 16) == (kLibraryIdBase >> 16), "%s #%d id %08x", paths[i], k, e.id);
            }
            char names[16][13];
            const int got = readNames(&fs, paths[i], h.count - 3, 16, names);
            EXPECT(got == 3 && names[0][0], "names %d", got);
            total += h.count;
            if (i > 0)
                EXPECT(std::strcmp(paths[i - 1], paths[i]) < 0, "sorted");
        }
        EXPECT(total == 512, "library presets %d", total);
        std::printf("library: %d banks, %d presets\n", n, total);
    }

    // 2. damaged banks are refused, each for its reason
    wipe(scratch);
    MockFs fs(scratch);
    makeFolders(&fs);
    {
        char buf[8192];
        char* paths[64];
        MockFs lfs(lib);
        listBanks(&lfs, "", buf, sizeof buf, paths, 64);
        const std::vector<uint8_t> good = slurp(lib + paths[0]);
        const std::string p = std::string(kUserDir) + "/x.crbank";
        struct Case
        {
            const char* what;
            Status want;
            void (*damage)(std::vector<uint8_t>&);
        } cases[] = {
            { "short", Status::kBadSize, [](auto& v) { v.resize(v.size() - 1); } },
            { "tiny", Status::kBadSize, [](auto& v) { v.resize(10); } },
            { "long", Status::kBadSize, [](auto& v) { v.push_back(0); } },
            { "magic", Status::kBadHeader, [](auto& v) { v[0] = 'X'; } },
            { "version", Status::kBadHeader, [](auto& v) { v[4] = 2; } },
            { "entry size", Status::kBadHeader, [](auto& v) { v[8] = 100; } },
            { "count", Status::kBadSize, [](auto& v) { v[10]++; } },
            { "a byte", Status::kBadCrc, [](auto& v) { v[kHeaderBytes + 20] ^= 1; } },
            { "patch magic", Status::kBadEntry, [](auto& v) { v[kHeaderBytes + 109] = 0; restamp(v); } },
            { "patch version", Status::kBadEntry, [](auto& v) { v[kHeaderBytes + 110] = 1; restamp(v); } },
            { "value 128", Status::kBadEntry, [](auto& v) { v[kHeaderBytes + 12 + 5] = 200; restamp(v); } },
            { "unused value", Status::kBadEntry, [](auto& v) { v[kHeaderBytes + 12 + CR_NP] = 1; restamp(v); } },
            { "name", Status::kBadEntry, [](auto& v) { v[kHeaderBytes + 11] = 'A'; restamp(v); } },
            { "steps", Status::kBadEntry, [](auto& v) { v[kHeaderBytes + 108] = 17; restamp(v); } },
            { "base", Status::kBadEntry, [](auto& v) { v[kHeaderBytes + 132] = 64; restamp(v); } },
            { "last entry", Status::kBadEntry,
              [](auto& v) { v[v.size() - kEntryBytes + 109] = 1; restamp(v); } },
        };
        for (auto& c : cases)
        {
            std::vector<uint8_t> v = good;
            c.damage(v);
            spit(scratch + p, v);
            const Status s = check(&fs, p.c_str(), nullptr);
            EXPECT(s == c.want, "damage '%s': %s, wanted %s", c.what, statusText(s), statusText(c.want));
            Entry e = anEntry("NEW", 0, 10);
            if (s != Status::kOk)
                EXPECT(append(&fs, p.c_str(), "x", e, 7) == s && slurp(scratch + p) == v,
                       "damage '%s': a damaged bank was written over", c.what);
        }
        EXPECT(check(&fs, "/nothing.crbank", nullptr) == Status::kMissing, "missing");
        fs.remove(p.c_str());
        std::printf("damage: %zu cases\n", sizeof cases / sizeof cases[0]);
    }

    // 3. Save As, Export, copy
    {
        Entry a = anEntry("FIRST", 3, 40), b = anEntry("SECOND", 63, 90), c = anEntry("THIRD", 0, 1);
        EXPECT(append(&fs, kMyPresets, "My Presets", a, 1234) == Status::kOk, "append 1");
        EXPECT(append(&fs, kMyPresets, "My Presets", b, 1234) == Status::kOk, "append 2");
        EXPECT(append(&fs, kMyPresets, "My Presets", c, 1234) == Status::kOk, "append 3");
        Header h;
        EXPECT(check(&fs, kMyPresets, &h) == Status::kOk && h.count == 3, "my presets");
        EXPECT(std::strcmp(h.name, "My Presets") == 0, "bank name");
        EXPECT(a.id != b.id && b.id != c.id && a.id != c.id, "ids differ");
        for (uint32_t id : { a.id, b.id, c.id })
            EXPECT((id >> 16) != (kLibraryIdBase >> 16) && id != 0, "user id %08x", id);
        Entry r;
        EXPECT(readEntry(&fs, kMyPresets, 1, r) == Status::kOk && std::memcmp(&r, &b, sizeof r) == 0, "entry 2 reads");
        char names[4][13];
        EXPECT(readNames(&fs, kMyPresets, 0, 4, names) == 3 && !std::strcmp(names[2], "THIRD"), "names");
        Entry bad = anEntry("BAD", 64, 0);
        EXPECT(append(&fs, kMyPresets, "My Presets", bad, 1) == Status::kBadEntry, "bad entry refused");
        EXPECT(check(&fs, kMyPresets, &h) == Status::kOk && h.count == 3, "still 3");
        const std::string ex = std::string(kExportDir) + "/SECOND.crbank";
        EXPECT(writeOne(&fs, ex.c_str(), "SECOND", b) == Status::kOk, "export one");
        EXPECT(check(&fs, ex.c_str(), &h) == Status::kOk && h.count == 1, "export reads");
        const std::string cp = std::string(kExportDir) + "/My Presets.crbank";
        EXPECT(copyBank(&fs, kMyPresets, cp.c_str()) == Status::kOk, "copy bank");
        EXPECT(slurp(scratch + cp) == slurp(scratch + kMyPresets), "copy is identical");
        // a user bank copied in (import) lists and checks
        spit(scratch + kUserDir + "/Imported.crbank", slurp(scratch + cp));
        char buf[4096];
        char* paths[8];
        const int n = listBanks(&fs, kUserDir, buf, sizeof buf, paths, 8);
        EXPECT(n == 2 && std::strstr(paths[0], "Imported") && std::strstr(paths[1], "My Presets"), "user banks %d", n);
        // nothing left behind
        EXPECT(!fs.exists((std::string(kMyPresets) + ".tmp").c_str()) &&
                 !fs.exists((std::string(kMyPresets) + ".bak").c_str()),
               "tmp/bak left");
    }

    // 4. power lost at every change of an append, to a bank and to no bank: after recover(), old or new, never damaged.
    // (withBank 2: the append turns a version 1 bank into version 2)
    TableRefs someRefs{};
    std::strcpy(someRefs.t[1].path, "A/x.wav");
    someRefs.t[1].bytes = 1;
    {
        int steps = 0, olds = 0, news = 0;
        for (int withBank = 0; withBank < 3; withBank++)
            for (long stop = 0;; stop++)
            {
                wipe(scratch);
                MockFs f(scratch);
                makeFolders(&f);
                std::vector<uint8_t> before;
                if (withBank)
                {
                    Entry e = anEntry("OLD", 1, 5);
                    append(&f, kMyPresets, "My Presets", e, 99);
                    before = slurp(scratch + kMyPresets);
                }
                f.ops = 0;
                f.stopAt = stop;
                Entry n = anEntry("NEW", 2, 6);
                const Status s = append(&f, kMyPresets, "My Presets", n, 5, withBank == 2 ? &someRefs : nullptr);
                const bool finished = !f.dead();
                f.stopAt = -1; // the power comes back
                recover(&f, kMyPresets);
                const std::vector<uint8_t> after = slurp(scratch + kMyPresets);
                Header h{};
                const Status c = check(&f, kMyPresets, &h);
                const bool isOld = withBank ? after == before : !f.exists(kMyPresets);
                const bool isNew = c == Status::kOk && h.count == (withBank ? 2 : 1);
                EXPECT(isOld || isNew, "power lost at change %ld (bank %d): %s, count %d", stop, withBank,
                       statusText(c), h.count);
                EXPECT(!f.exists((std::string(kMyPresets) + ".tmp").c_str()) &&
                         !f.exists((std::string(kMyPresets) + ".bak").c_str()),
                       "left behind at %ld", stop);
                steps++;
                olds += isOld;
                news += isNew && !isOld;
                if (finished)
                {
                    EXPECT(s == Status::kOk && isNew, "the full write (bank %d)", withBank);
                    break;
                }
            }
        std::printf("power cuts: %d (old bank %d, new bank %d)\n", steps, olds, news);
    }

    tableTests(scratch);

    std::printf(g_fail ? "bank_test: %d FAILED\n" : "bank_test: PASSED\n", g_fail);
    return g_fail ? 1 : 0;
}
