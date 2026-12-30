// Twisted: see test_system_folder.py. The card and its checks are those of test_file_powercut.cpp
#define main other_main
#include "test_file_powercut.cpp"
#undef main
#include "SystemFolder.h"
alignas(4) static uint8_t big[SystemFolder::kIoBytes];
static SystemFolder sys;
static SystemFolder::State move(bool toSystem, int cancelAt = -1)
{
    SdPaths::reset(); sys.start(&fs, toSystem, big);
    for (int i = 0; i < 100000; i++) { if (i == cancelAt) { sys.cancel(); return SystemFolder::State::kIdle; } if (sys.getState() == SystemFolder::State::kAsk) sys.go(); if (sys.getState() == SystemFolder::State::kDone || sys.getState() == SystemFolder::State::kError) break; sys.step(); }
    return sys.getState();
}
static bool startsWith(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }
static bool has(const Tree& t, const std::vector<uint8_t>& v, const char* below) { for (auto& i : t) if (startsWith(i.first, below) && i.second == v) return true; return false; }
// what a call finds through SdPaths: folder + name
static std::vector<uint8_t> through(const Tree& t, SdPaths::Folder f, const std::string& name) { const auto i = t.find(std::string(SdPaths::dir(&fs, f)) + "/" + name); return i == t.end() ? std::vector<uint8_t>() : i->second; }
int main()
{
    setvbuf(stdout, nullptr, _IOLBF, 0); newFileManager.fs = &fs; int bad = 0; long cuts = 0; std::vector<uint8_t> work(4096);
    auto check = [&](bool ok, const std::string& what) { bad += !ok; printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str()); };
    for (int format : { FM_FAT32, FM_EXFAT })
    {
        const char* kind = format == FM_FAT32 ? "FAT32: " : "exFAT: "; log_ = nullptr; powerFor = -1; std::fill(card.begin(), card.end(), 0);
        MKFS_PARM p{ (BYTE)(format | FM_SFD), 1, 1, 512, (DWORD)(format == FM_EXFAT ? 4096 : 512) }; if (f_mkfs("", &p, work.data(), work.size()) != FR_OK) return 2; mount();
        for (const char* d : { "Effects", "Effects/Presets", "Effects/Presets/Tape stretch", "Envelopes", "Themes", "Patches", "Patches/WTFM", "Patches/empty", "System", "System/Effects", "System/Synths", "Projects", "Crafty" }) f_mkdir(d);
        put("Effects/tape.ptfx", data(9000, 1)); put("Effects/long name of an effect (v2).ptfx", data(40000, 2)); put("Effects/same.ptfx", data(700, 3)); put("Effects/samesize.ptfx", data(800, 4)); put("Effects/Presets/Tape stretch/my preset.ptp", data(300, 5));
        put("Envelopes/000.wav", data(2000, 6)); put("Themes/Night.json", data(1500, 7)); put("Patches/WTFM/Reese one.patch", data(900, 8)); put("Patches/WTFM/none.patch", {});
        put("System/Effects/tape.ptfx", data(5000, 11)); put("System/Effects/same.ptfx", data(700, 3)); put("System/Effects/samesize.ptfx", data(800, 14)); put("System/Effects/polyend.ptfx", data(600, 15)); put("Projects/p.mt", data(3000, 16)); put("Crafty/user.bin", data(500, 17));
        mount(); Tree was; if (!read(was).empty()) return 2;
        SdPaths::reset(); check(!strcmp(SdPaths::dir(&fs, SdPaths::kEffects), "Effects") && !strcmp(SdPaths::dir(&fs, SdPaths::kPatches), "Patches") && !strcmp(SdPaths::dir(&fs, SdPaths::kFonts), "Fonts"), std::string(kind) + "before: the old folders are used, as in all versions until now");

        std::vector<Write> undo; log_ = &undo; auto s = move(true); const long there = undo.size(); mount(); Tree after; std::string w = read(after); SdPaths::reset();
        bool ok = s == SystemFolder::State::kDone && w.empty(); for (auto& i : was) if (!startsWith(i.first, "System/")) ok &= after.count(i.first) && after[i.first] == i.second;
        check(ok, std::string(kind) + "there: finished, every old file and folder untouched " + w);
        check(sys.counts().files == 9 && sys.counts().fresh == 6 && sys.counts().different == 1 && sys.getCopied() == 8 && sys.getSetAside() == 2, std::string(kind) + "counts: 9 files, 6 new, 1 of another size; 8 copied (one differed only inside), 2 kept as _1");
        ok = through(after, SdPaths::kEffects, "tape.ptfx") == data(9000, 1) && through(after, SdPaths::kEffects, "samesize.ptfx") == data(800, 4) && through(after, SdPaths::kEffects, "polyend.ptfx") == data(600, 15) && through(after, SdPaths::kPatches, "WTFM/Reese one.patch") == data(900, 8) && after.count("System/Effects/tape_1.ptfx") && after["System/Effects/tape_1.ptfx"] == data(5000, 11) && after["System/Effects/samesize_1.ptfx"] == data(800, 14) && after.count("System/Synths/Patches/empty/") && !strcmp(SdPaths::dir(&fs, SdPaths::kFonts), "System/Fonts");
        check(ok, std::string(kind) + "what sounded before is used from System; what was in System is kept with a number");
        // new work in System, then back
        put("System/Effects/new one.ptfx", data(1234, 20)); put("System/Synths/Patches/WTFM/Reese one.patch", data(950, 21)); mount(); Tree work2; read(work2); const size_t mark = undo.size();
        s = move(false); const long back = undo.size() - mark; mount(); Tree home; w = read(home); SdPaths::reset();
        ok = s == SystemFolder::State::kDone && w.empty() && through(home, SdPaths::kEffects, "new one.ptfx") == data(1234, 20) && !strcmp(SdPaths::dir(&fs, SdPaths::kEffects), "Effects") && through(home, SdPaths::kPatches, "WTFM/Reese one.patch") == data(950, 21) && home["Patches/WTFM/Reese one_1.patch"] == data(900, 8);
        for (auto& i : work2) if (startsWith(i.first, "System/") && i.first != SdPaths::kLayoutFile) ok &= home.count(i.first) && home[i.first] == i.second;
        for (auto& i : was) if (i.second.size() && !startsWith(i.first, "System/")) ok &= has(home, i.second, i.first.substr(0, i.first.find('/')).c_str());
        check(ok, std::string(kind) + "back: the old folders are used, with everything made in the meantime; no content lost " + w);

        // power cuts, there and back
        for (int way = 0; way < 2; way++)
        {
            std::string wrong; const Tree& start = way ? work2 : was; const Tree& end = way ? home : after; if (way == 0) swapBack(undo); // first: back to the beginning
            if (way == 1) { undo.clear(); mount(); move(true); put("System/Effects/new one.ptfx", data(1234, 20)); put("System/Synths/Patches/WTFM/Reese one.patch", data(950, 21)); mount(); undo.clear(); }
            for (long k = 1; k < (way ? back : there) && wrong.empty(); k++, cuts++)
            {
                mount(); powerFor = k; move(way == 0); powerFor = -1; mount(); SdPaths::reset(); FileRecovery::recover(&fs);
                Tree t; wrong = read(t); const bool changed = t.count(SdPaths::kLayoutFile) == (way ? 0u : 1u);
                for (auto& i : t) if (i.first.find("TMP") != std::string::npos) wrong = "left over " + i.first;
                for (auto& i : start) // the folders in use: nothing gone, nothing changed
                { const bool sys_ = startsWith(i.first, "System/"); if (sys_ == (way == 1) && i.first != SdPaths::kLayoutFile && (!t.count(i.first) || t[i.first] != i.second)) wrong = "changed " + i.first; }
                for (auto& i : start) if (i.second.size() && i.first != SdPaths::kLayoutFile && !has(t, i.second, startsWith(i.first, "System/") ? "System/" : i.first.substr(0, i.first.find('/')).c_str())) wrong = "lost " + i.first;
                if (!strcmp(SdPaths::dir(&fs, SdPaths::kEffects), "System/Effects") != (changed == (way == 0))) wrong = "wrong folder in use";
                if (wrong.empty() && !changed) { if (move(way == 0) != SystemFolder::State::kDone) wrong = "next run does not finish"; mount(); Tree u; if (wrong.empty()) wrong = read(u); for (auto& i : end) if (wrong.empty() && (!u.count(i.first) || u[i.first] != i.second)) wrong = "next run: not the same " + i.first; }
                if (!wrong.empty()) wrong += " (cut after " + std::to_string(k) + ")";
                swapBack(undo);
            }
            check(wrong.empty(), std::string(kind) + (way ? "back" : "there") + ", the power goes after every sector: folders in use untouched, the next run ends the same " + wrong);
            if (way == 0) { mount(); bool fine = true; for (int c = 0; c < 60; c++) { move(true, c); mount(); Tree t; fine &= read(t).empty(); for (auto& i : was) if (!startsWith(i.first, "System/")) fine &= t[i.first] == i.second; for (auto& i : t) fine &= i.first.find("TMP") == std::string::npos; swapBack(undo); mount(); } check(fine, std::string(kind) + "Cancel at any step: nothing unfinished left"); }
        }
        // a full card
        log_ = nullptr; std::vector<uint8_t> fill_(1000000, 9); for (int i = 0; i < 60 && put("Projects/big" + std::to_string(i), fill_); i++) {} mount(); SdPaths::reset(); if (SdPaths::isSystemInUse(&fs)) f_unlink(SdPaths::kLayoutFile); f_unlink("System/Envelopes/000.wav"); Tree full; read(full); s = move(true); mount(); Tree t; w = read(t);
        check(s == SystemFolder::State::kError && w.empty() && t == full, std::string(kind) + "a full card: refused before anything is written (" + sys.getError() + ")");
    }
    printf("\nsystem folder: %ld power cuts; %d failed\n", cuts, bad); return bad != 0;
}
