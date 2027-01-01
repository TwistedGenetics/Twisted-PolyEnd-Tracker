#pragma once
// Twisted (CE-009, prototype): which plugin each synth part has, kept with the project in a file of its own (kFile), so that
// the project file keeps its format. Older firmware does not read it; there such a part becomes a built-in synth.
#include "Platform.h"
#include "PsynEngine.h"

namespace twpsyn
{
static constexpr int kSynthType = 100; // synthType while the project is open: far from the built-in ones (0 to 12), which may grow
// In the project file: a number that all firmware knows. v1.21.0 and Polyend's stop dead on one that they don't know, at
// every start, as the open project is loaded again
static constexpr int kStandIn = 0;
static constexpr char kFile[] = "synthplugins.bin";
static constexpr char kFolder[] = "System/Synths"; // where CE 1.1.1 has them
static constexpr char kOldFolder[] = "Synths";

class PluginParts
{
  public:
    void read(FileSystem* fs, const char* projectFolder); // no file, or a damaged one: no names
    bool write(FileSystem* fs, const char* projectFolder) const;
    static void copy(FileSystem* fs, const char* fromFolder, const char* toFolder);

    const char* file(int part) const { return data.file[part]; } // "PHZ.psyn"; "" none was chosen
    const char* code(int part) const { return data.code[part]; } // "PHZ"
    void set(int part, const char* fileName, const char* code, FileSystem* fs = nullptr, const char* path = nullptr); // path: the file, for its identity
    void clear(int part) { set(part, "", ""); }
    bool any() const;
    static bool find(FileSystem* fs, const char* fileName, char* path, int size); // false: not on the card
    // A plugin is its content: another file of the same name is another version of it, or another plugin
    enum class Fit : uint8_t
    {
        kNone,    // no plugin was chosen
        kSame,
        kOther,   // only another file has its name
        kMissing
    };
    Fit locate(FileSystem* fs, int part, char* path, int size) const;
    bool isDamaged() const { return damaged; } // there is a file, but not a whole one: it is not written over

  private:
    struct Data
    {
        char id[4];
        uint32_t version;
        char file[kParts][64];
        char code[kParts][12];
        uint32_t bytes[kParts], mark[kParts]; // of the whole .psyn file. 0: not known
        uint32_t sum;
    };
    static uint32_t sumOf(const Data& d);
    static bool markOf(FileSystem* fs, const char* path, uint32_t& bytes, uint32_t& mark);
    Data data{};
    bool damaged = false;
};

// A plugin that brings the Tracker down while it is loaded would do so again at every start, as the last project is opened by
// itself. So its name is written to the card first and taken away when the Tracker has run on for kTrialMs. A start that still
// finds it holds that plugin back, silent and with its patch kept, until the player chooses it again by hand.
class PluginTrial
{
  public:
    static constexpr char kFile[] = "System/PluginTrial.bin", kFolder[] = "System";
    static constexpr uint32_t kTrialMs = 10000;
    bool mayLoad(FileSystem* fs, const char* name);    // false: held back
    // The plugin test firmware runs plugins only from a card that says so. Looked at once in each start
    static constexpr char kTestFile[] = "System/PluginTest.txt";
    bool isTestCard(FileSystem* fs);
    bool begin(FileSystem* fs, const char* name);      // false: the card can't be written, don't load
    void allow(FileSystem* fs, const char* name);      // chosen by hand
    void update(FileSystem* fs, uint32_t now);         // main loop, when nothing else uses the card
  private:
    struct Data
    {
        char id[4]; // TWTR
        uint32_t version, held[kParts], trying[kParts], sum;
    };
    void load(FileSystem* fs);
    bool write(FileSystem* fs) const;
    static uint32_t of(const char* name);
    Data data{};
    bool loaded = false, started = false, testCard = false;
    uint32_t since = 0;
};
} // namespace twpsyn
