// Twisted (TG-111, TG-156): the wavetable list, its index file, the favourites and the list steps, on the firmware's own
// code and a mock card.   browser_test <scratch folder>
#include "BrowseStep.h"
#include "CraftyTables.h"
#include "Favourites.h"
#include "mock_fs.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <vector>

namespace t = twisted_tables;
namespace fav = twisted_favourites;
unsigned testMs = 0;
namespace twisted_tables { void restart(); }
namespace twisted_favourites { void restart(); }

static int bad = 0;
#define EXPECT(c, ...) do { if (!(c)) { bad++; std::printf("FAIL %d: ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)
static std::string root;
static void sh(const std::string& c) { if (system(c.c_str()) != 0) std::exit(2); }
static void file(const std::string& rel)
{
    const std::string p = root + "/Crafty/Wavetables/" + rel;
    sh("mkdir -p \"" + p.substr(0, p.rfind('/')) + "\"");
    std::ofstream(p) << "x";
}
static std::string read(const std::string& p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
static void write(const std::string& p, const std::string& v) { std::ofstream(p, std::ios::binary) << v; }
static const std::string index_() { return root + "/Crafty/TableIndex.txt"; }

static int scan(MockFs& fs, int max = 100000) // until nothing is wanted; returns the steps
{
    testMs += 60000;
    t::requestScan();
    int n = 0;
    do
        t::service(&fs);
    while (t::scanning() && ++n < max);
    return n;
}
static std::map<std::string, int> numbers()
{
    std::map<std::string, int> m;
    for (int i = 1; i <= t::total(); i++)
        if (t::isPresent(i))
            m[t::path(i)] = i;
    return m;
}
static void fresh() { sh("rm -rf '" + root + "' && mkdir -p '" + root + "/Crafty/Wavetables'"); t::restart(); fav::restart(); }
static std::string folderOf(int id) { char b[24]; t::folderText(id, b, sizeof b); return b; }
static std::string fileOf(int id) { char b[24]; t::fileText(id, b, sizeof b); return b; }

int main(int, char** a)
{
    root = a[1];
    // ---- one click, one item; SHIFT ten; whatever the wheel's acceleration made of it
    using twisted_browse::step;
    EXPECT(step(1, 1, false) == 1 && step(9, 2, false) == 2 && step(-14, -3, false) == -3 && step(26, 4, false) == 4, "clicks");
    EXPECT(step(1, 1, true) == 10 && step(-100, -2, true) == -20 && step(-5, 0, false) == -1 && step(0, 3, false) == 0, "shift");
    twisted_browse::Rest rest;
    rest.moved(1000);
    EXPECT(!rest.due(1149) && rest.due(1150) && !rest.due(5000) && !rest.now(), "rest");
    rest.moved(0xFFFFFFF0u);
    EXPECT(!rest.due(0x10) && rest.due(0xFFFFFFF0u + 200), "rest across the clock's end");

    // ---- the order: by folder, then name; a sub-folder after its own folder
    MockFs fs(root);
    fresh();
    for (auto* f : { "top.wav", "Bass/z.wav", "Bass/Sub/one.wav", "Bass/a.WAV", "Bass 2/x.wav", "aa/B.wav", "aa/a.wav", "Solo/only.wav",
                     "bass/notes.txt", ".hidden/no.wav", "Bass/.x.wav" })
        file(f);
    for (int i = 0; i < 25; i++) file("Ten/T" + std::string(i < 10 ? "0" : "") + std::to_string(i) + ".wav");
    EXPECT(!t::known(), "not known yet");
    scan(fs);
    EXPECT(t::known() && fs.openScans == 0, "scan done, folder closed");
    std::string order;
    for (int id = t::stepFolder(0, 1), last = 0; id != last; last = id, id = t::stepFolder(id, 1))
        order += folderOf(id) + ">" + fileOf(id) + " ";
    EXPECT(order == "(Main folder)>top aa>a Bass>a Bass/Sub>one Bass 2>x Solo>only Ten>T00 ", "order: %s", order.c_str());
    const int t0 = t::idOf("Ten/T00.wav");
    EXPECT(t::place(t0).number == 1 && t::place(t0).count == 25, "place %d/%d", t::place(t0).number, t::place(t0).count);
    EXPECT(t::stepFile(t0, -1) == t0 && t::stepFile(t0, 1) == t::idOf("Ten/T01.wav"), "one");
    EXPECT(t::stepFile(t0, 10) == t::idOf("Ten/T10.wav") && t::stepFile(t0, 30) == t::idOf("Ten/T24.wav"), "ten, and the end");
    EXPECT(t::stepFile(t::idOf("Ten/T04.wav"), -10) == t0, "SHIFT near the start");
    EXPECT(t::stepFolder(t0, 1) == t0 && t::stepFolder(t::idOf("Ten/T07.wav"), 1) == t::idOf("Ten/T07.wav"), "last folder");
    EXPECT(t::stepFolder(t::idOf("top.wav"), -1) == 0 && t::stepFolder(0, -1) == 0 && t::stepFolder(t0, -10) == 0, "Off");
    EXPECT(t::stepFolder(t::idOf("Ten/T07.wav"), -1) == t::idOf("Solo/only.wav") && t::stepFile(0, 1) == 0, "folder down");
    EXPECT(t::idOf("ten/t07.WAV") == t::idOf("Ten/T07.wav"), "any case");
    // every turn there and back: exactly one file a click
    for (int id = t0, i = 0; i < 24; i++) { const int n = t::stepFile(id, 1); EXPECT(n != id && t::stepFile(n, -1) == id, "there and back"); id = n; }
    char b[24];
    t::shorten("Very Long Name Of A Wavetable Take 02", 37, b, sizeof b);
    EXPECT(std::string(b) == "Very Long N~able Take 02" || (std::strlen(b) == 23 && std::strstr(b, "~") && std::string(b).substr(16) == "Take 02"), "short: %s", b);

    // ---- a re-scan, step by step: nothing on the card ever looks missing, and the list is never out of order (TWP-078)
    const auto before = numbers();
    file("Bass/m.wav");
    testMs += 60000;
    t::requestScan();
    int steps = 0;
    do
    {
        t::service(&fs);
        for (auto& [p, id] : before)
            EXPECT(t::isPresent(id) && t::idOf(p.c_str()) == id, "%s missing at step %d", p.c_str(), steps);
        EXPECT(t::stepFile(t0, 1) == before.at("Ten/T01.wav") && t::place(t0).count == 25, "step %d", steps);
        steps++;
    } while (t::scanning());
    EXPECT(t::stepFile(t::idOf("Bass/a.WAV"), 1) == t::idOf("Bass/m.wav"), "the new file is in its place");
    // a missing file: its neighbours are where it was
    const int m = t::idOf("Bass/m.wav");
    sh("rm '" + root + "/Crafty/Wavetables/Bass/m.wav'");
    scan(fs);
    EXPECT(!t::isPresent(m) && fileOf(m) == "m" && t::place(m).count == 0, "missing");
    EXPECT(t::stepFile(m, 1) == t::idOf("Bass/z.wav") && t::stepFile(m, -1) == t::idOf("Bass/a.WAV"), "around a missing file");

    // ---- a read error at every entry: the old list stays, whole; later the walk succeeds
    const auto list = numbers();
    file("New/late.wav");
    fs.scanned = 0;
    scan(fs);
    const long entries = fs.scanned;
    sh("rm -r '" + root + "/Crafty/Wavetables/New'");
    scan(fs);
    file("New/late.wav");
    for (long k = 0; k < entries; k++)
    {
        testMs += 60000;
        t::requestScan();
        fs.scanned = 0;
        fs.scanFails = k;
        for (int i = 0; i < 2000 && t::scanning(); i++)
            t::service(&fs);
        fs.scanFails = -1;
        EXPECT(numbers() == list && fs.openScans == 0 && t::trouble(), "a read error at entry %ld", k);
    }
    scan(fs);
    EXPECT(t::isPresent(t::idOf("New/late.wav")) && !t::trouble(), "after the errors");
    // a file is renamed or deleted: the card's side closes the folder; the list stays, and the next walk is complete
    file("Ten/T99.wav");
    for (int k = 1; k < 40; k++) // at every step of the walk
    {
        const auto had = numbers();
        testMs += 60000;
        t::requestScan();
        for (int i = 0; i < k; i++) t::service(&fs);
        fs.scanDir_close();
        for (int i = 0; i < 100; i++) t::service(&fs);
        for (auto& [p, id] : had) EXPECT(t::isPresent(id), "%s missing: the folder was closed at step %d", p.c_str(), k);
    }
    scan(fs);
    EXPECT(t::place(t0).count == 26, "the walk after it");

    // ---- the index (TWP-079): the numbers survive a restart, and any interrupted write
    auto now = numbers();
    t::restart();
    scan(fs);
    EXPECT(numbers() == now, "a restart");
    const std::string whole = read(index_());
    for (auto* f : { "Z/one.wav", "Z/two.wav", "Z/three.wav" }) file(f);
    for (long k = 0; k < 9; k++) // the power, or the card, goes at every change of the write
    {
        write(index_(), whole);
        t::restart();
        fs.ops = 0;
        fs.stopAt = k;
        testMs += 60000;
        for (int i = 0; i < 5000 && t::scanning(); i++) t::service(&fs);
        const auto given = numbers(); // projects may have been saved with these
        fs.stopAt = -1;
        t::restart();
        scan(fs);
        for (auto& [p, id] : given)
            EXPECT(t::path(id) && p == t::path(id), "stopped at %ld: number %d was %s, is %s", k, id, p.c_str(), t::path(id) ? t::path(id) : "-");
        for (auto& [p, id] : now)
            EXPECT(t::idOf(p.c_str()) == id, "stopped at %ld: %s moved", k, p.c_str());
        EXPECT(t::isPresent(t::idOf("Z/three.wav")), "stopped at %ld: found later", k);
    }
    // an index that ends in the middle of a line at every byte of its last 40
    for (size_t cut = whole.size() - 40; cut < whole.size(); cut++)
    {
        write(index_(), whole.substr(0, cut));
        t::restart();
        scan(fs);
        const auto first = numbers();
        t::restart();
        scan(fs);
        EXPECT(numbers() == first, "cut at %zu: numbers change after a second restart", cut);
    }
    // it cannot be read: no numbers at all, and it is not written to
    write(index_(), whole);
    t::restart();
    fs.reads = 0;
    fs.readFails = 0;
    testMs += 60000;
    for (int i = 0; i < 50; i++) t::service(&fs);
    fs.readFails = -1;
    EXPECT(!t::known() && t::total() == 0 && std::string(t::trouble()) == "Index error" && read(index_()) == whole, "unreadable index");
    testMs += 60000;
    while (t::scanning() || !t::known()) t::service(&fs);
    for (auto& [p, id] : now) EXPECT(t::idOf(p.c_str()) == id, "after an unreadable index: %s", p.c_str());
    // another card with another index
    write(index_(), "Solo/only.wav\r\nBass/z.wav\r\n");
    scan(fs);
    EXPECT(t::idOf("Solo/only.wav") == 1 && t::idOf("Bass/z.wav") == 2, "another card's numbers");
    // repeated lines, line ends of every kind
    write(index_(), "A.wav\nB.wav\r\nA.wav\n\n\nSolo/only.wav");
    t::restart();
    scan(fs);
    EXPECT(t::idOf("A.wav") == 1 && t::idOf("Solo/only.wav") == 3, "repeated lines");
    EXPECT(read(index_()).find("Solo/only.wav\r\n") != std::string::npos, "the last line was finished");

    // ---- favourites
    fresh();
    for (auto* f : { "a/1.wav", "a/2.wav", "b/1.wav", "b/2.wav", "c/1.wav" }) file(f);
    scan(fs);
    fav::load(&fs);
    EXPECT(fav::count() == 0 && t::stepFavourite(0, 1) == 0, "none");
    EXPECT(fav::set(&fs, "table", "c/1.wav", true) == fav::Set::kOk && fav::set(&fs, "table", "a/2.wav", true) == fav::Set::kOk &&
           fav::set(&fs, "preset", "54470001", true) == fav::Set::kOk, "set");
    const int f1 = t::stepFavourite(0, 1), f2 = t::stepFavourite(f1, 1);
    EXPECT(std::string(t::path(f1)) == "a/2.wav" && std::string(t::path(f2)) == "c/1.wav" && t::stepFavourite(f2, 1) == f2 &&
           t::stepFavourite(f2, -1) == f1 && t::stepFavourite(f1, -1) == f1 && t::stepFavourite(f1, 10) == f2, "steps");
    EXPECT(t::placeInFavourites(f2).number == 2 && t::placeInFavourites(f2).count == 2 && !fav::has("table", "54470001"), "place, kinds");
    fav::set(&fs, "table", "A/2.WAV", false);
    fav::restart();
    fav::load(&fs);
    EXPECT(fav::count() == 2 && fav::has("table", "C/1.wav") && fav::has("preset", "54470001") && !fav::has("table", "a/2.wav"), "read back");
    for (long k = 0; k < 2; k++) // the card stops in the middle
    {
        fs.ops = 0;
        fs.stopAt = k;
        EXPECT(fav::set(&fs, "table", "b/1.wav", true) == fav::Set::kNotSaved && !fav::has("table", "b/1.wav"), "not saved");
        fs.stopAt = -1;
    }
    EXPECT(fav::set(&fs, "table", "b/2.wav", true) == fav::Set::kOk, "after it");
    fav::restart();
    fav::load(&fs);
    EXPECT(fav::has("table", "b/2.wav") && fav::has("table", "c/1.wav") && fav::count() == 3, "the next line was not joined: %d", fav::count());
    for (int i = 0; i < 1100; i++) { char n[16]; std::snprintf(n, sizeof n, "%08X", i); fav::set(&fs, "x", n, true); }
    EXPECT(fav::count() == fav::kMax && fav::set(&fs, "x", "zz", true) == fav::Set::kFull && fav::has("table", "c/1.wav"), "full");

    // ---- the limits
    fresh();
    sh("cd '" + root + "/Crafty/Wavetables' && for d in $(seq 1 41); do mkdir F$d; ( cd F$d; for f in $(seq 1 100); do : > W$f.wav; done ); done");
    steps = scan(fs);
    EXPECT(t::known() && t::total() == t::kMaxTables && t::trouble() && std::string(t::trouble()) == "List full", "4,100 files: %d", t::total());
    std::vector<std::string> names;
    int walked = 0;
    for (int f = t::stepFolder(0, 1), last = 0; f != last; last = f, f = t::stepFolder(f, 1))
        walked += t::place(f).count;
    EXPECT(walked == t::kMaxTables, "all are reached: %d", walked);
    now = numbers();
    std::printf("4,000 files: %d steps; ", steps);
    std::printf("again, unchanged: %d steps\n", scan(fs));
    t::restart();
    scan(fs);
    EXPECT(numbers() == now, "4,000 numbers after a restart");
    std::printf(bad ? "browser test: %d FAILED\n" : "browser test: passed\n", bad);
    return bad != 0;
}
