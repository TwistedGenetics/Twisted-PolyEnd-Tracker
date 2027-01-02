#ifndef INTERFACE_FILEMANAGER_PROJECTJOB_H_
#define INTERFACE_FILEMANAGER_PROJECTJOB_H_

// Twisted (TG-157 to 163): looks at projects, collects all that one needs into an archive, checks an archive and brings a
// project back from it. Specification: docs/specs/PROJECT_ARCHIVE_AND_RECOVERY.md
//
// An archive is a folder in "Project Archives": the project as it was saved, "Assets" with what it needs from the rest of
// the card, and archive.txt, which names every file with its size and CRC-32. It is a project for any firmware; only Restore
// brings its assets to where the synths look for them, and gives them the numbers that they have on this card.
//
// In steps of at most 32 KB. A new archive or project is made under another name and gets its own at the very end
// (FileRecovery): a power cut leaves all of it or nothing. Existing files are never changed.
#include "FileOpsWorker.h"
#include "config.h"
#include "engines/ProjectEngines.h"
#include "engines/ProjectSounds.h"

#include <cstdint>

#if defined(FEATURE_SYNTH)
#define TW_PROJECT_JOB 1
#else
#define TW_PROJECT_JOB 0
#endif

class ProjectJob
{
  public:
    enum class Op : uint8_t
    {
        kCheck,
        kCheckAll, // path: the folder with the projects
        kCollect,
        kVerify,
        kRestore,
        kRelink, // TG-164
        kBackup, // TG-168, 169: what has changed since the last one
        kBackupAll,  // TG-174. path: the folder with the projects
        kCollectAll,
        kTidy, // TG-172. path: a backup folder: how many and how big. 0008.txt: those before it can go, after a question
        // TG-176 (ProjectZip.cpp)
        kZip,     // an archive's folder into one file beside it
        kUnzip,   // any ZIP file with a project or an archive in it
        kTestZip, // reads every byte of it
    };
    enum class State : uint8_t
    {
        kIdle,
        kRunning,
        kAsk, // line1() and line2(): go() or cancel()
        kDone,
        kError
    };
    // What the firmware knows and the job doesn't
    struct Host
    {
        // A project that is moved or copied knows its own name and path. dir: where it is now
        void (*tellPath)(const char* dir, const char* finalPath);
        const char* firmware; // "1.25.0"
    };
    static constexpr uint32_t kIoBytes = 32 * 1024;
    static constexpr char kBackupFolder[] = "Project Backups";
    static constexpr char kArchiveFolder[] = "Project Archives";
    static constexpr char kReportFolder[] = "Project Reports";
    static constexpr char kProjectFolder[] = "Projects";
    static constexpr char kManifest[] = "archive.txt";
    static constexpr int kFormat = 1;

    // io: kIoBytes, 32-bit aligned
    // as: the project that `path` is the unsaved state of ("Workspace"), for its backups
    void start(Op op, FileSystem* fs, const char* path, uint8_t* io, const Host& host, const char* as = nullptr);
    void step();
    void go();
    void cancel(); // whatever was begun goes away again

    State getState() const { return state; }
    Op getOp() const { return op; }
    int getPercent() const;
    const char* title() const { return titleText; }
    const char* line1() const { return first; }
    const char* line2() const { return second; }
    const char* reportPath() const { return report; } // "": none was written
    static bool isArchive(FileSystem* fs, const char* path);
    static bool isZip(const char* path);
    // One version of a backup (0003.txt), or the folder of a project's backups: then its last one. Returns its number, 0: no backup
    static int isBackup(FileSystem* fs, const char* path);
    // TG-180: a version's own name. It is a small file beside its list, "0003 Before the mix.txt", which older firmware does
    // not look at; `path` may be it, too. A backup with a name stays when older ones are deleted.
    static constexpr int kNameLength = 40;
    static bool backupName(FileSystem* fs, const char* path, char* out, int size); // false: it has none
    static const char* nameBackup(FileSystem* fs, const char* path, const char* name); // "": no name again. nullptr: done

  private:
    enum class Work : uint8_t
    {
        kNone,
        kWaitLists,
        // check
        kNextProject,
        kProjectFile,
        kPatterns,
        kInstruments,
        kPatches,
        kRelinkFind,
        kRelinkRecord,
        kRelinkUse,
        kRelinkLook, // in the archives, then in the project's backups
        kRelinkBring,
        kRelinkPlace,
        kRelinkSettle,
        // collect
        kMeasure,
        kBeginArchive,
        kTree,
        kAssets,
        kEndArchive,
        // backup
        kBeginBackup,
        kBackupTree,
        kBackupAssets,
        kEndBackup,
        // verify and restore
        kManifestHead,
        kManifestFiles,
        kInstall,
        kSettle,
        kBeginProject,
        kProjectFiles,
        kEndProject,
        // tidy
        kTidyFiles,
        kTidyLists,
        kTidyDelete,
        // ZIP
        kZipList,
        kZipMeasure,
        kZipBegin,
        kZipFiles,
        kZipData,
        kZipIndex,
        kUnzipOpen,
        kUnzipLook,
        kUnzipBegin,
        kUnzipFiles,
        kUnzipData,
        kUnzipEnd,
    };
    static constexpr int kDepth = 8;
    static constexpr int kInstruments = 48, kPatterns = 255;
    struct Walk // every file below a folder, one folder after the other
    {
        char root[kMaxFilePathLen + 1];
        char below[kMaxFilePathLen + 1]; // the entry, from the root on
        uint16_t index[kDepth], length[kDepth];
        int depth;
    };
    enum class Entry : uint8_t
    {
        kFile,
        kFolder,
        kEnd,
        kError
    };
    struct Found
    {
        int problems, missing, notes, patterns, instruments, streamed, assets;
        uint64_t audio;
    };

    void begin(Walk& w, const char* root);
    Entry next(Walk& w, uint32_t& size);
    void leave(Walk& w) { w.length[w.depth - 1] = 0; } // the folder it has just given: not into it

    void fail(const char* text, const char* what = nullptr);
    void finish();
    void line(const char* format, ...) __attribute__((format(printf, 2, 3)));    // of the report
    void problem(const char* format, ...) __attribute__((format(printf, 2, 3))); // the same, counted
    void entry(const char* format, ...) __attribute__((format(printf, 2, 3)));   // of the manifest
    bool openReport(const char* name);

    void stepCheck();
    void checkProjectFile();
    void checkPattern();
    void listInstruments();
    bool hasMoreSlices(int instrument, int check);
    void checkInstrument();
    void checkPatch(int part);
    void checkFrozen(int slot);
    void verdict();
    void findRelink();
    void lookForLost();
    bool setPool(); // of this project's backups. false: the path is too long
    bool readPatch(const char* path, int part, int& type, int& count);
    int believeRecord(int part, int type, int count, int n);
    bool soundOf(int i);
    bool onThisCard(int i);

    void stepCollect();
    void stepBackup();
    void writeHead(const char* what);
    void intoPool(const char* from);
    bool poolFile(uint32_t crc, uint32_t bytes, char* to, int size) const;
    bool sourceOf(const char* below, uint32_t crc, uint32_t bytes, char* to, int size) const; // of a file that the list names
    bool assetFile(int i, char* to, int size) const;
    bool isBatch() const { return op == Op::kCheckAll || op == Op::kBackupAll || op == Op::kCollectAll; }
    bool collects() const { return op == Op::kCollect || op == Op::kCollectAll; }
    void projectDone(); // finish(), or the next one
    void collectAsset();
    bool tellArchive();
    bool assetPath(const project_engines::Ref& r, char* to, int size) const;

    void stepRestore();
    void stepTidy();
    // ZIP
    struct ZipEntry
    {
        uint32_t crc, packed, bytes, at, nameCrc;
        uint16_t method;
        char name[kMaxFilePathLen + 1];
    };
    void startZip();
    void stepZip();
    void stepUnzip();
    void zipHeader(uint32_t crc, uint32_t bytes, const char* below); // and then its data
    bool put(const void* data, uint32_t n);                         // into the ZIP
    bool nextZipEntry(ZipEntry& e);                                 // of the index at its end. false: fail()
    bool rewindIndex();
    int inflate(); // into io, until it is full or the file ends. Returns how many bytes are new, -1: damaged
    int inBits(int n);
    int inSymbol(const uint16_t* count, const uint16_t* symbol);
    bool inTables();
    static int buildTable(uint16_t* count, uint16_t* symbol, const uint8_t* length, int n); // codes left over. Below 0: too many

    const char* ownPath() const { return asProject[0] != '\0' ? asProject : project; }
    bool nextLine(); // of the manifest, into text. false: its end, or fail()
    void takeRef(char* fields);
    void installRef();
    bool writeRecord(const char* dir);
    bool writeFrozen(const char* dir);
    void resolveRefs();
    bool rewritePatches(const char* dir);

    // One file, 32 KB a step, then read again and compared
    void copy(const char* from, const char* to, bool compare, uint32_t expected);
    void check(const char* path, uint32_t expected); // reads only
    bool stepFile(); // false: not done yet, or fail()
    void closeAll();
    bool makeFolders(const char* path); // those that the file is in
    static uint32_t crcOf(uint32_t crc, const void* data, uint32_t n);
    uint64_t onCard(uint64_t bytes) const { return cluster ? (bytes + cluster - 1) / cluster * cluster : bytes; }

    FileSystem* fs = nullptr;
    uint8_t* io = nullptr;
    Host host{};
    State state = State::kIdle;
    Op op = Op::kCheck;
    Work work = Work::kNone;
    bool reserved = false;

    char project[kMaxFilePathLen + 1]{}; // that is read
    char target[kMaxFilePathLen + 1]{};  // that is made
    char asProject[kMaxFilePathLen + 1]{}; // "": `project` itself
    char part[kMaxFilePathLen + 1]{};    // while it is made; "": nothing begun
    char path[kMaxFilePathLen + 1]{}, other[kMaxFilePathLen + 1]{};
    char report[kMaxFilePathLen + 1]{};
    char titleText[48]{}, first[80]{}, second[80]{};
    char text[640]{}; // a line of a file
    Walk projects{}, tree{};
    Found found{};
    int projectCount = 0, projectsBad = 0;
    int at = 0; // pattern, instrument or asset
    uint16_t projectVersion = 0;
    char instrumentName[kInstruments][kMaxFileNameLen + 1]{};
    uint8_t instrumentKind[kInstruments]{}; // 0: none, 1: .pti, 2: .mti

    static constexpr int kFrozenSlots = 48, kFrozenPart = 3; // a part's number that means: a frozen sound (PatternStore.h)
    project_engines::Ref ref[project_engines::kMaxRefs]{};
    int refs = 0;
    int engineType[3]{};
    float value[project_engines::kMaxParams]{};
    bool set[project_engines::kMaxParams]{};
    uint16_t place[project_engines::kMaxParams]{}; // of the value in the patch file; 0: not there
    int newPlace[project_engines::kMaxRefs]{};     // restore: on this card. -1: not possible
    bool installed[project_engines::kMaxRefs]{};
    struct
    {
        uint32_t at, bytes; // in the project's own record. 0: on the card
    } soundAt[project_engines::kMaxRefs]{};
    float rawValue[project_engines::kMaxRefs]{}; // of the parameter in the patch
    bool rawSet[project_engines::kMaxRefs]{};
    char soundFile[8]{};         // which of the record's files is whole: added to its name
    bool recordDamaged = false;  // and none of them is
    bool recordAnew = false;     // the player wants it written again

    uint64_t total = 0, moved = 0, needed = 0;
    uint32_t cluster = 0;
    int fileCount = 0;

    FileSystem::FileHandle reading = nullptr, writing = nullptr, reportFile = nullptr, manifest = nullptr;
    bool fileActive = false, comparing = false;
    char copyTo[kMaxFilePathLen + 1]{};
    uint32_t fileSize = 0, fileDone = 0, fileCrc = 0, wantCrc = 0, checkCrc = 0;
    bool haveWant = false;

    uint32_t manifestCrc = 0;
    uint32_t bufferAt = 0, bufferFill = 0; // lines are read through `buffer`
    char buffer[512]{};
    int waited = 0;
    // A project's backups: Project Backups/<Name>/0001.txt ... and Files/<CRC>_<size>, each file once
    char pool[kMaxFilePathLen + 1]{}; // "": an archive
    uint32_t listCrc = 0, lastCrc = 0, assetCrc[project_engines::kMaxRefs]{}, assetBytes[project_engines::kMaxRefs]{};
    int version = 0, added = 0, failedInRow = 0;
    uint64_t addedBytes = 0;
    bool hashing = false;
    uint8_t phase = 0;
    int broughtBack = 0;
    int candidate = 0; // relink: the number of the file that is asked for
    // ZIP
    struct
    {
        uint32_t indexAt, indexSize, listBytes, listCrc;
        uint32_t written, packedLeft, before;
        int entries, top;      // top: of every name, the length of the folder that all are in
        uint16_t method;
        bool whole;            // the last pass: what was written is read again
        uint32_t bits;
        int bitCount, mode;    // 0: a block begins, 1: stored, 2: symbols
        bool last;
        uint32_t left, distance, windowAt;
        uint32_t inAt, inFill;
        uint16_t lengthCount[16], lengthSymbol[288], distanceCount[16], distanceSymbol[30];
        ZipEntry entry;
        alignas(4) uint8_t in[4096];
    } z{};
};

#endif
