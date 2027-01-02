#include "ProjectJob.h"
#include "MoreSlicesCheck.h"

#if TW_PROJECT_JOB
#include "FileRecovery.h"
#include "ProjectJobText.h"
#include "engines/CraftyTableRefs.h"
#include "engines/CraftyTables.h"
#include "instrumentFileValidation.h"
#include "patternFileValidation.h"
#include "util_string.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <strings.h>

using project_engines::Kind;
using project_engines::Ref;
using namespace project_job_text;

namespace
{
// Of the files, as mtStructs.h and fileManagerDefs.h have them (ProjectJobLayout.cpp compares)
constexpr uint32_t kProjectBytes = 2324, kFileHeader = 16, kInstrumentBytes = 372;
constexpr int kProjectVersion = 17, kNewestProject = 18, kInstrumentVersion = 9; // 18: Polyend's, which we read too
constexpr int kNameAt = 5, kLengthAt = 44, kStreamAt = 56 + 3;                   // in strInstrument
constexpr int kWaitSteps = 60000;
constexpr const char* kListName = "~LIST.TMP"; // of a backup, until it is complete

// The number in "0003 Before the mix.txt". 0: not such a name
int namedNumber(const char* name)
{
    char* end;
    const long n = strtol(name, &end, 10);
    const size_t length = strlen(name);
    return end == name + 4 && *end == ' ' && length > 9 && strcasecmp(name + length - 4, ".txt") == 0 && n > 0 ? static_cast<int>(n) : 0;
}
// The folder that a backup is in, or `path` itself
const char* backupFolder(const char* path, char* to, size_t size)
{
    polystrncpy(to, path, size);
    const size_t n = strlen(to);
    if (char* const slash = strrchr(to, '/'); slash != nullptr && n > 4 && strcasecmp(to + n - 4, ".txt") == 0)
        *slash = '\0';
    return to;
}
} // namespace

uint32_t ProjectJob::crcOf(uint32_t crc, const void* data, uint32_t n) // CRC-32, as in a ZIP file
{
    static constexpr uint32_t kPart[16] = { 0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4, 0x4DB26158, 0x5005713C,
                                            0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C, 0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C };
    crc = ~crc;
    for (const uint8_t* p = static_cast<const uint8_t*>(data); n > 0; n--)
    {
        crc ^= *p++;
        crc = kPart[crc & 15] ^ (crc >> 4);
        crc = kPart[crc & 15] ^ (crc >> 4);
    }
    return ~crc;
}

//====================================================================================================== start and end
void ProjectJob::start(Op what, FileSystem* fileSystem, const char* from, uint8_t* buffer32k, const Host& h, const char* as)
{
    new (this) ProjectJob(); // in its place: it is too big for the stack
    if (as != nullptr)
        FileOpsWorker::normalizePath(as, asProject, sizeof(asProject));
    fs = fileSystem;
    io = buffer32k;
    host = h;
    op = what;
    state = State::kRunning;
    FileOpsWorker::normalizePath(from, project, sizeof(project));
    FileRecovery::recover(fs);
    work = Work::kWaitLists;
    uint64_t free = 0;
    if (!fs->getFreeSpace(free, cluster))
        cluster = 0;
    switch (op)
    {
        case Op::kCheck: snprintf(titleText, sizeof(titleText), "Checking..."); break;
        case Op::kCheckAll: snprintf(titleText, sizeof(titleText), "Checking all projects..."); break;
        case Op::kRelink:
        case Op::kCollect: snprintf(titleText, sizeof(titleText), "Looking at the project..."); break;
        case Op::kVerify:
        case Op::kRestore: snprintf(titleText, sizeof(titleText), "Checking the archive..."); break;
        case Op::kBackup:
        case Op::kBackupAll:
        case Op::kCollectAll: snprintf(titleText, sizeof(titleText), "Looking at the projects..."); break;
        case Op::kTidy: snprintf(titleText, sizeof(titleText), "Looking at the backups..."); break;
        case Op::kZip: snprintf(titleText, sizeof(titleText), "Looking at the archive..."); break;
        case Op::kUnzip:
        case Op::kTestZip: snprintf(titleText, sizeof(titleText), "Reading the ZIP..."); break;
    }
    if (op >= Op::kZip)
        return startZip();
    if (isBatch())
    {
        begin(projects, project);
        if (op != Op::kCheckAll)
        {
            snprintf(first, sizeof(first), op == Op::kBackupAll ? "Back up all projects in %.36s?" : "Collect all projects in %.36s?", project);
            snprintf(second, sizeof(second), op == Op::kBackupAll ? "Only what has changed is written" : "One new archive for each");
            state = State::kAsk;
        }
    }
    else if (const int number = op == Op::kVerify || op == Op::kRestore ? isBackup(fs, project) : 0; number > 0)
    {
        version = number;
        polystrncpy(pool, project, sizeof(pool));
        if (char* const end = strrchr(pool, '.'); end != nullptr && strcasecmp(end, ".txt") == 0)
            *strrchr(pool, '/') = '\0';
        snprintf(titleText, sizeof(titleText), "Checking backup %d...", version);
    }
    else if (op == Op::kTidy)
    {
        const int number = isBackup(fs, project);
        polystrncpy(pool, project, sizeof(pool));
        if (char* const end = strrchr(pool, '.'); end != nullptr && strcasecmp(end, ".txt") == 0)
        {
            *strrchr(pool, '/') = '\0';
            at = number; // the first one that stays
        }
        version = isBackup(fs, pool);
        if (number == 0)
            fail("This is not a backup", nameOf(project));
        work = Work::kTidyFiles;
    }
    else if (op == Op::kVerify || op == Op::kRestore ? !isArchive(fs, project) : !FileOpsWorker::isProject(fs, project))
        fail(op == Op::kVerify || op == Op::kRestore ? "This is not an archive" : "This is not a project", nameOf(project));
}

bool ProjectJob::isArchive(FileSystem* fs, const char* path)
{
    char file[kMaxFilePathLen + 1];
    return FileOpsWorker::isProject(fs, path) && FileOpsWorker::joinPath(path, kManifest, file, sizeof(file)) && fs->exists(file);
}

int ProjectJob::isBackup(FileSystem* fs, const char* path)
{
    const auto numberOf = [](const char* name)
    {
        char* end;
        const long n = strtol(name, &end, 10);
        return end == name + 4 && strcasecmp(end, ".txt") == 0 && n > 0 ? static_cast<int>(n) : 0;
    };
    if (const int named = namedNumber(nameOf(path)); named > 0)
    {
        char list[kMaxFilePathLen + 1];
        snprintf(list, sizeof(list), "%.*s%04d.txt", static_cast<int>(nameOf(path) - path), path, named);
        return isBackup(fs, list);
    }
    char dir[kMaxFilePathLen + 1], file[kMaxFilePathLen + 1];
    polystrncpy(dir, path, sizeof(dir));
    int number = numberOf(nameOf(path));
    if (number > 0)
        *strrchr(dir, '/') = '\0';
    if (!isBelow(dir, kBackupFolder) || strlen(dir) <= strlen(kBackupFolder) || !FileOpsWorker::joinPath(dir, "Files", file, sizeof(file)) || !fs->exists(file))
        return 0;
    if (number > 0)
        return fs->exists(path) ? number : 0;
    if (!fs->nesDir_open(dir))
        return 0;
    char name[kMaxFilePathLen + 1];
    uint8_t isDir, isHidden;
    uint32_t bytes;
    while (fs->nesDir_readItem(name, &isDir, &isHidden, &bytes))
        if (!isDir)
            number = std::max(number, numberOf(name));
    fs->nesDir_close();
    return number;
}

bool ProjectJob::backupName(FileSystem* fs, const char* path, char* out, int size)
{
    out[0] = '\0';
    const int number = isBackup(fs, path);
    char dir[kMaxFilePathLen + 1], name[kMaxFilePathLen + 1];
    if (number == 0 || !fs->nesDir_open(backupFolder(path, dir, sizeof(dir))))
        return false;
    uint8_t isDir, isHidden;
    uint32_t bytes;
    bool is = false;
    while (!is && fs->nesDir_readItem(name, &isDir, &isHidden, &bytes))
    {
        is = !isDir && namedNumber(name) == number;
        if (is)
            snprintf(out, size, "%.*s", static_cast<int>(strlen(name)) - 9, name + 5);
    }
    fs->nesDir_close();
    return is;
}

const char* ProjectJob::nameBackup(FileSystem* fs, const char* path, const char* name)
{
    const int number = isBackup(fs, path);
    if (number == 0)
        return "This is not a backup";
    while (*name == ' ')
        name++;
    int length = static_cast<int>(strlen(name));
    while (length > 0 && (name[length - 1] == ' ' || name[length - 1] == '.'))
        length--;
    if (length > kNameLength)
        return "The name is too long";
    char dir[kMaxFilePathLen + 1], old[kNameLength + 30], file[kMaxFilePathLen + 1], fresh[kMaxFilePathLen + 1];
    const bool had = backupName(fs, path, old, sizeof(old));
    backupFolder(path, dir, sizeof(dir));
    if (length > 0)
    {
        if (snprintf(fresh, sizeof(fresh), "%s/%04d %.*s.txt", dir, number, length, name) >= static_cast<int>(sizeof(fresh)))
            return "A path is too long";
        if (fs->exists(fresh)) // it has this name, whatever the capitals
            return nullptr;
        auto [isOpen, to] = fs->openFile(fresh, FileSystem::kWriteCreateNew);
        bool ok = isOpen;
        if (isOpen)
        {
            const int n = snprintf(file, sizeof(file), "The name of the backup %04d.txt beside this file.\r\n", number);
            ok = fs->writeFile(file, n, to) == n;
            fs->closeFile(to);
            if (!ok)
                fs->remove(fresh);
        }
        if (!ok)
            return "Can't write on the card";
    }
    if (had && snprintf(file, sizeof(file), "%s/%04d %s.txt", dir, number, old) < static_cast<int>(sizeof(file)) && !fs->remove(file))
        return "Can't write on the card";
    return nullptr;
}

void ProjectJob::closeAll()
{
    for (FileSystem::FileHandle* f : { &reading, &writing, &reportFile, &manifest })
    {
        if (*f != nullptr)
            fs->closeFile(*f);
        *f = nullptr;
    }
    fileActive = false;
}

void ProjectJob::fail(const char* why, const char* what)
{
    if (state == State::kError)
        return;
    if (isBatch() && work > Work::kNextProject && ++failedInRow < 3 && strncmp(why, "Write error", 11) != 0 && strncmp(why, "Can't write", 11) != 0)
    {
        line("  => FAILED: %s%s%s\r\n", why, what != nullptr ? ": " : "", what != nullptr ? what : "");
        projectsBad++;
        FileSystem::FileHandle keep = reportFile;
        reportFile = nullptr;
        cancel();
        reportFile = keep;
        state = State::kRunning;
        work = Work::kNextProject;
        return;
    }
    if (reportFile != nullptr)
        line("\r\nSTOPPED: %s%s%s", why, what != nullptr ? ": " : "", what != nullptr ? what : "");
    cancel();
    snprintf(first, sizeof(first), "%s", why);
    snprintf(second, sizeof(second), "%.70s", what != nullptr ? what : "");
    state = State::kError;
}

void ProjectJob::cancel()
{
    if (state == State::kIdle)
        return;
    closeAll();
    if (part[0] != '\0')
    {
        fs->exists(part) && (op == Op::kZip ? fs->remove(part) : fs->removeDirWithFiles(part));
        FileRecovery::end(fs, !fs->exists(part));
        part[0] = '\0';
    }
    if (pool[0] != '\0' && op != Op::kVerify && op != Op::kRestore && op != Op::kTidy) // files that have arrived stay: the next backup uses them
    {
        if (FileOpsWorker::joinPath(pool, kListName, other, sizeof(other)) && fs->exists(other))
            fs->remove(other);
        snprintf(other, sizeof(other), "%.240s/Files/%s", pool, FileRecovery::kPartName);
        if (fs->exists(other))
            fs->remove(other);
        FileRecovery::end(fs, !fs->exists(other));
    }
    FileRecovery::finish(fs);
    state = State::kIdle;
}

void ProjectJob::projectDone()
{
    failedInRow = 0;
    if (!isBatch())
        return finish();
    line("  => %s. %s\r\n", first, second);
    work = Work::kNextProject;
}

void ProjectJob::finish()
{
    closeAll();
    FileRecovery::finish(fs);
    state = State::kDone;
}

void ProjectJob::go()
{
    if (state == State::kAsk)
        state = State::kRunning;
}

int ProjectJob::getPercent() const
{
    if (total == 0)
        return 0;
    const uint64_t p = moved * 100 / total;
    return p > 99 ? 99 : static_cast<int>(p);
}

void ProjectJob::step()
{
    if (state != State::kRunning)
        return;
    if (fileActive)
    {
        stepFile();
        return;
    }
    if (work == Work::kWaitLists)
    {
        if (project_engines::ready())
            work = isBatch() ? Work::kNextProject : op == Op::kVerify || op == Op::kRestore ? Work::kManifestHead : Work::kProjectFile;
        else if (++waited > kWaitSteps)
            fail("The card's wavetables and banks can't be read", "Try again in a moment");
        if (work == Work::kProjectFile && op != Op::kCollect && op != Op::kBackup && !openReport(nameOf(project)))
            fail("Can't write on the card");
        if (work == Work::kNextProject && !openReport(op == Op::kCheckAll ? "All projects" : op == Op::kBackupAll ? "Back up all" : "Collect all"))
            fail("Can't write on the card");
        return;
    }
    if (work < Work::kMeasure)
        stepCheck();
    else if (work < Work::kBeginBackup)
        stepCollect();
    else if (work < Work::kManifestHead)
        stepBackup();
    else if (work < Work::kTidyFiles)
        stepRestore();
    else if (work < Work::kZipList)
        stepTidy();
    else if (work < Work::kUnzipOpen)
        stepZip();
    else
        stepUnzip();
}

//====================================================================================================== text
void ProjectJob::line(const char* format, ...)
{
    if (reportFile == nullptr)
        return;
    char out[400];
    va_list a;
    va_start(a, format);
    const int n = std::min<int>(vsnprintf(out, sizeof(out) - 2, format, a), sizeof(out) - 3);
    va_end(a);
    memcpy(out + n, "\r\n", 2);
    if (fs->writeFile(out, n + 2, reportFile) != n + 2)
    {
        fs->closeFile(reportFile); // the check itself goes on
        reportFile = nullptr;
    }
}

void ProjectJob::problem(const char* format, ...)
{
    found.problems++;
    char out[360];
    va_list a;
    va_start(a, format);
    vsnprintf(out, sizeof(out), format, a);
    va_end(a);
    line("  PROBLEM  %s", out);
}

void ProjectJob::entry(const char* format, ...)
{
    if (manifest == nullptr)
        return;
    va_list a;
    va_start(a, format);
    const int n = vsnprintf(text, sizeof(text) - 2, format, a);
    va_end(a);
    if (n < 0 || n >= static_cast<int>(sizeof(text)) - 2)
        return fail("A path is too long");
    memcpy(text + n, "\r\n", 2);
    manifestCrc = crcOf(manifestCrc, text, n + 2);
    if (fs->writeFile(text, n + 2, manifest) != n + 2)
        fail("Write error (SD full?)");
}

bool ProjectJob::openReport(const char* name)
{
    if (!fs->exists(kReportFolder))
        fs->mkdir(0, kReportFolder);
    snprintf(report, sizeof(report), "%s/%.80s.txt", kReportFolder, name);
    auto [isOpen, file] = fs->openFile(report, FileSystem::kWriteCreateNew);
    reportFile = isOpen ? file : nullptr;
    if (!isOpen)
        report[0] = '\0';
    return isOpen;
}

//====================================================================================================== folders
void ProjectJob::begin(Walk& w, const char* root)
{
    memset(&w, 0, sizeof(w));
    polystrncpy(w.root, root, sizeof(w.root));
    w.depth = 1;
}

ProjectJob::Entry ProjectJob::next(Walk& w, uint32_t& bytes)
{
    // length[d]: of `below` up to the folder at depth d. The folder just given is entered now, unless leave() was called
    while (w.depth > 0)
    {
        const int d = w.depth - 1;
        if (d > 0 && w.length[d] == 0)
        {
            w.depth--;
            continue;
        }
        w.below[w.length[d]] = '\0';
        char dir[kMaxFilePathLen + 1], name[kMaxFilePathLen + 1];
        if (w.length[d] == 0)
            polystrncpy(dir, w.root, sizeof(dir));
        else if (!FileOpsWorker::joinPath(w.root, w.below, dir, sizeof(dir)))
            return Entry::kError;
        if (!fs->nesDir_open(dir))
            return Entry::kError;
        uint8_t isDir = 0, isHidden = 0;
        uint16_t i = 0;
        bool there;
        while ((there = fs->nesDir_readItem(name, &isDir, &isHidden, &bytes)))
        {
            // names with a dot in front: a computer's own notes
            if (name[0] != '.' && i++ == w.index[d])
                break;
        }
        fs->nesDir_close();
        if (!there)
        {
            w.depth--;
            continue;
        }
        w.index[d]++;
        const int n = snprintf(w.below + w.length[d], sizeof(w.below) - w.length[d], "%s%s", w.length[d] ? "/" : "", name);
        if (n < 0 || n >= static_cast<int>(sizeof(w.below)) - w.length[d])
            return Entry::kError;
        if (!isDir)
            return Entry::kFile;
        if (w.depth >= kDepth)
            return Entry::kError;
        w.length[w.depth] = static_cast<uint16_t>(w.length[d] + n);
        w.index[w.depth] = 0;
        w.depth++;
        return Entry::kFolder;
    }
    return Entry::kEnd;
}

bool ProjectJob::makeFolders(const char* file)
{
    char dir[kMaxFilePathLen + 1];
    polystrncpy(dir, file, sizeof(dir));
    for (char* s = strchr(dir + 1, '/'); s != nullptr; s = strchr(s + 1, '/'))
    {
        *s = '\0';
        if (!fs->exists(dir) && !fs->mkdir(0, dir))
            return false;
        *s = '/';
    }
    return true;
}

//====================================================================================================== one file
void ProjectJob::copy(const char* from, const char* to, bool compare, uint32_t expected)
{
    auto [canRead, r] = fs->openFile(from, FileSystem::kRead);
    if (!canRead)
        return fail("Can't read a file", from);
    reading = r;
    if (!makeFolders(to))
        return fail("Can't write on the card");
    auto [canWrite, w] = fs->openFile(to, FileSystem::kWriteCreateNew);
    if (!canWrite)
        return fail("Can't write on the card");
    writing = w;
    polystrncpy(copyTo, to, sizeof(copyTo));
    fileSize = static_cast<uint32_t>(fs->getFileSize(reading));
    fileDone = fileCrc = 0;
    haveWant = compare;
    wantCrc = expected;
    comparing = false;
    fileActive = true;
}

void ProjectJob::check(const char* file, uint32_t expected)
{
    auto [canRead, r] = fs->openFile(file, FileSystem::kRead);
    if (!canRead)
        return fail("A file is missing", nameOf(file));
    reading = r;
    if (file != copyTo)
        polystrncpy(copyTo, file, sizeof(copyTo));
    fileSize = static_cast<uint32_t>(fs->getFileSize(reading));
    fileDone = checkCrc = 0;
    fileCrc = expected;
    comparing = true;
    fileActive = true;
}

bool ProjectJob::stepFile()
{
    const uint32_t want = std::min(kIoBytes, fileSize - fileDone);
    if (want > 0 && fs->readFile(io, want, reading) != static_cast<int32_t>(want))
    {
        fail("Read error", nameOf(copyTo));
        return false;
    }
    if (!comparing)
    {
        if (want > 0 && fs->writeFile(io, want, writing) != static_cast<int32_t>(want))
        {
            fail("Write error (SD full?)");
            return false;
        }
        fileCrc = crcOf(fileCrc, io, want);
    }
    else
        checkCrc = crcOf(checkCrc, io, want);
    fileDone += want;
    moved += want;
    if (fileDone < fileSize)
        return false;
    fs->closeFile(reading);
    reading = nullptr;
    if (comparing)
    {
        fileActive = comparing = false;
        if (hashing)
        {
            hashing = false;
            fileCrc = checkCrc;
        }
        if (checkCrc != fileCrc)
            fail("A file is damaged", nameOf(copyTo));
        return state == State::kRunning;
    }
    fs->closeFile(writing);
    writing = nullptr;
    if (haveWant && fileCrc != wantCrc)
    {
        fail("A file is damaged", nameOf(copyTo));
        return false;
    }
    // what has arrived on the card is read again
    const uint32_t crc = fileCrc, bytes = fileSize;
    fileActive = false;
    check(copyTo, crc);
    if (state == State::kRunning && fileSize != bytes)
        fail("Write error (SD full?)");
    return false;
}

//====================================================================================================== TG-157 to 159: the check
void ProjectJob::stepCheck()
{
    switch (work)
    {
        case Work::kNextProject:
        {
            uint32_t bytes;
            const Entry e = next(projects, bytes);
            if (e == Entry::kFolder)
            {
                FileOpsWorker::joinPath(projects.root, projects.below, project, sizeof(project));
                if (FileOpsWorker::isProject(fs, project))
                {
                    leave(projects);
                    work = Work::kProjectFile;
                }
            }
            else if (e == Entry::kError)
            {
                line("PROBLEM  A folder can't be read: %s", projects.below);
                projectsBad++;
                projects.depth--; // the others
            }
            else if (e == Entry::kEnd)
            {
                const char* const what = op == Op::kCheckAll ? "%d projects, %d with problems" : op == Op::kBackupAll ? "%d projects backed up, %d with problems" : "%d projects collected, %d with problems";
                snprintf(first, sizeof(first), what, projectCount, projectsBad);
                line("\r\n%s", first);
                snprintf(second, sizeof(second), "%.70s", report);
                finish();
            }
            break;
        }
        case Work::kProjectFile: checkProjectFile(); break;
        case Work::kPatterns:
            for (int i = 0; i < 8 && at <= kPatterns; i++)
                checkPattern();
            if (at > kPatterns)
            {
                listInstruments();
                at = 0;
                work = Work::kInstruments;
            }
            break;
        case Work::kInstruments:
            if (at < kInstruments)
                checkInstrument();
            if (++at >= kInstruments)
            {
                at = 0;
                work = Work::kPatches;
            }
            break;
        case Work::kPatches:
            if (at < 3)
                checkPatch(at++);
            else if (at < 3 + kFrozenSlots)
                checkFrozen(at++ - 3);
            else if (op == Op::kRelink)
            {
                at = 0;
                work = Work::kRelinkFind;
            }
            else
                verdict();
            break;
        case Work::kRelinkFind: findRelink(); break;
        case Work::kRelinkRecord: // yes
            recordAnew = true;
            line("  The record of its sounds is written anew, from what is at their places on this card");
            work = Work::kRelinkFind;
            break;
        case Work::kRelinkLook: lookForLost(); break;
        case Work::kRelinkBring: // yes
        {
            pool[0] = '\0';
            snprintf(other, sizeof(other), "%s/%s", kTables, ref[at].path);
            char making[kMaxFilePathLen + 1], from[kMaxFilePathLen + 1];
            polystrncpy(from, path, sizeof(from));
            if (!makeFolders(other) || !FileRecovery::besideTarget(other, FileRecovery::kPartName, making) || !FileRecovery::begin(fs, FileRecovery::Step::kCopy, other))
                return fail("Can't write on the card");
            work = Work::kRelinkPlace;
            copy(from, making, false, 0);
            break;
        }
        case Work::kRelinkPlace:
        {
            char making[kMaxFilePathLen + 1];
            snprintf(other, sizeof(other), "%s/%s", kTables, ref[at].path);
            const bool ok = FileRecovery::besideTarget(other, FileRecovery::kPartName, making) && FileRecovery::takePlace(fs, making, other);
            FileRecovery::end(fs, ok);
            if (!ok)
                return fail("Can't write on the card");
            line("  Brought back %s", other);
            broughtBack++;
            for (int k = refs - 1; k >= at; k--)
                if (ref[k].kind == Kind::kTable && strcmp(ref[k].path, ref[at].path) == 0)
                    ref[k].here = true;
            at++;
            twisted_tables::rescanNow();
            waited = 0;
            work = Work::kRelinkSettle;
            break;
        }
        case Work::kRelinkSettle:
            if (project_engines::settled())
                work = Work::kRelinkFind;
            else if (++waited > kWaitSteps)
                fail("The card's lists can't be read", "The new files stay. Try again");
            break;
        case Work::kRelinkUse: // yes
            newPlace[at] = candidate;
            line("  Relinked %s: now %s", ref[at].path, twisted_tables::path(candidate));
            at++;
            work = Work::kRelinkFind;
            break;
        default: break;
    }
}

// TG-164: a wavetable file that is not where it was, but one of the same name is somewhere else. Each is asked for
void ProjectJob::findRelink()
{
    if (at == 0)
        std::fill(std::begin(newPlace), std::end(newPlace), -1);
    if (recordDamaged && !recordAnew)
    {
        snprintf(first, sizeof(first), "The record of its sounds is damaged");
        snprintf(second, sizeof(second), "Does it sound right? Make a new one?");
        work = Work::kRelinkRecord;
        state = State::kAsk;
        return;
    }
    for (; at < refs; at++)
    {
        const Ref& r = ref[at];
        if (r.here)
            continue;
        int count = 0, best = -1, sure = 0; // of those with the same name, the one whose folders are the same, from the last one on
        const auto sameEnd = [](const char* a, const char* b)
        {
            int folders = 0;
            const char *x = a + strlen(a), *y = b + strlen(b);
            while (x > a && y > b && strncasecmp(x - 1, y - 1, 1) == 0)
            {
                x--;
                y--;
                folders += *x == '/';
            }
            return folders + (x == a && y > b && y[-1] == '/') + (y == b && x > a && x[-1] == '/');
        };
        for (int id = 1; id <= twisted_tables::total() && r.kind == Kind::kTable && r.path[0] != '\0'; id++)
        {
            const char* const p = twisted_tables::path(id);
            if (p == nullptr || strcasecmp(nameOf(p), nameOf(r.path)) != 0 || !twisted_tables::isPresent(id))
                continue;
            count++;
            if (const int same = sameEnd(p, r.path); same >= best)
            {
                sure = same > best ? 1 : sure + 1;
                best = same;
                candidate = id;
            }
            line("  Found    %s", p);
        }
        const int found = count;
        count = count > 1 && sure == 1 ? 1 : count;
        for (int k = 0; k < at && count == 1; k++)
            if (newPlace[k] == candidate && ref[k].kind == Kind::kTable && ref[k].value == r.value)
            {
                newPlace[at] = candidate; // the same for another part or oscillator
                count = 0;
            }
        if (found == 0 && newPlace[at] < 0 && r.kind == Kind::kTable && r.path[0] != '\0') // nowhere on the card, but perhaps in an archive or a backup
        {
            bool tried = false;
            for (int k = 0; k < at; k++)
                tried |= ref[k].kind == Kind::kTable && !ref[k].here && strcmp(ref[k].path, r.path) == 0;
            snprintf(other, sizeof(other), "%s/%s", kTables, r.path);
            if (!tried && !fs->exists(other))
            {
                phase = 0;
                candidate = 0;
                work = Work::kRelinkLook;
                return;
            }
        }
        if (newPlace[at] >= 0 || count != 1)
        {
            if (count > 1)
                line("  %s: %d files have this name, choose one in the synth's editor", r.path, count);
            continue;
        }
        snprintf(first, sizeof(first), "Missing: %.40s", r.name);
        snprintf(second, sizeof(second), "Use %.44s?", twisted_tables::path(candidate));
        work = Work::kRelinkUse;
        state = State::kAsk;
        return;
    }
    int changed = 0, open = 0;
    for (int i = 0; i < refs; i++)
    {
        changed += newPlace[i] >= 0;
        open += !ref[i].here && newPlace[i] < 0;
    }
    if (changed > 0 || recordAnew)
    {
        if (!rewritePatches(project))
            return;
        for (int i = 0; i < refs; i++)
        {
            crafty_banks::TableRef file{};
            if (newPlace[i] < 0 || crafty_library::tableRefOf(fs, newPlace[i], file) != crafty_library::TableFit::kSame)
                continue;
            ref[i].here = true;
            ref[i].bytes = file.bytes;
            ref[i].mark = file.crc;
            ref[i].whole = 0;
            snprintf(ref[i].path, sizeof(ref[i].path), "%s", file.path);
        }
        if (!writeRecord(project) || !writeFrozen(project))
            return;
    }
    if (broughtBack > 0)
        snprintf(first, sizeof(first), "%d brought back, %d relinked, %d missing", broughtBack, changed, open);
    else
        snprintf(first, sizeof(first), recordAnew && changed == 0 ? "The record is new" : changed == 0 && open == 0 ? "Nothing is missing" : "%d relinked, %d still missing", changed, open);
    snprintf(second, sizeof(second), changed > 0 || recordAnew || broughtBack > 0 ? "Open the project again to hear it" : "The project is as it was");
    line("  => %s\r\n", first);
    finish();
}

// An archive has the file at its own path; a backup's list tells which of its files it is. The newest first. The one of the
// right size and content, if the project knows them
void ProjectJob::lookForLost()
{
    const Ref& r = ref[at];
    const auto fits = [&](const char* file)
    { return fs->exists(file) && (r.bytes == 0 || (fs->getFileSize(file) == r.bytes && (r.whole == 0 || project_sounds::wholeMark(fs, file, io) == r.whole))); };
    const auto ask = [&](const char* where)
    {
        snprintf(first, sizeof(first), "Missing: %.40s", r.name);
        snprintf(second, sizeof(second), "Bring it back from %.40s?", where);
        line("  In       %s", path);
        work = Work::kRelinkBring;
        state = State::kAsk;
    };
    if (phase == 0) // one archive a step
    {
        char name[kMaxFilePathLen + 1];
        uint8_t isDir = 0, isHidden = 0;
        uint32_t bytes = 0;
        int i = 0;
        bool is = false;
        if (fs->exists(kArchiveFolder) && fs->nesDir_open(kArchiveFolder))
        {
            while ((is = fs->nesDir_readItem(name, &isDir, &isHidden, &bytes)) && i++ < candidate) {}
            fs->nesDir_close();
        }
        candidate++;
        if (is)
        {
            if (isDir && snprintf(path, sizeof(path), "%s/%.100s/%s/%s/%s", kArchiveFolder, name, kAssets, kTables, r.path) < static_cast<int>(sizeof(path)) && fits(path))
                ask(name);
            return;
        }
        phase = 1;
        candidate = setPool() ? isBackup(fs, pool) : 0;
        return;
    }
    if (candidate <= 0)
    {
        pool[0] = '\0';
        at++;
        work = Work::kRelinkFind;
        return;
    }
    const int number = candidate--; // one backup a step
    snprintf(path, sizeof(path), "%.240s/%04d.txt", pool, number);
    if (!fs->exists(path))
        return;
    auto [isOpen, file] = fs->openFile(path, FileSystem::kRead);
    if (!isOpen)
        return;
    manifest = file;
    manifestCrc = bufferAt = bufferFill = 0;
    snprintf(other, sizeof(other), "%s/%s/%s", kAssets, kTables, r.path);
    bool is = false;
    while (!is && nextLine() && strncmp(text, "end\t", 4) != 0)
    {
        if (strncmp(text, "file\t", 5) != 0)
            continue;
        char* f = text + 5;
        const uint32_t crc = strtoul(field(f), nullptr, 16), bytes = strtoul(field(f), nullptr, 10);
        is = strcasecmp(field(f), other) == 0 && poolFile(crc, bytes, path, sizeof(path)) && fits(path);
    }
    if (state != State::kRunning) // a damaged list
        return;
    fs->closeFile(manifest);
    manifest = nullptr;
    char where[24];
    snprintf(where, sizeof(where), "backup %d", number);
    if (is)
        ask(where);
}

void ProjectJob::checkProjectFile()
{
    found = Found();
    refs = 0;
    recordDamaged = false;
    soundFile[0] = '\0';
    at = 1;
    projectVersion = 0;
    line("%s", project);
    projectCount++;
    snprintf(titleText, sizeof(titleText), "%s %.28s...", op == Op::kCheck || op == Op::kCheckAll ? "Checking" : "Looking at", nameOf(project));
    total = moved = needed = 0;
    fileCount = 0;
    FileOpsWorker::joinPath(project, "project.mt", path, sizeof(path));
    auto [isOpen, file] = fs->openFile(path, FileSystem::kRead);
    int32_t got = -1;
    uint32_t bytes = 0;
    if (isOpen)
    {
        bytes = static_cast<uint32_t>(fs->getFileSize(file));
        got = fs->readFile(io, std::min(bytes, kIoBytes), file);
        fs->closeFile(file);
    }
    work = Work::kPatterns;
    const int version = got >= static_cast<int>(kFileHeader) ? io[8] : 0;
    if (got < static_cast<int>(kFileHeader) || io[0] != 'M' || io[1] != 'T' || u16(io + 2) != 0 || version == 0)
        problem("project.mt can't be read or is no project file");
    else if (version > kNewestProject)
        problem("made by newer firmware (project format %d, this firmware knows %d)", version, kNewestProject);
    else if (u16(io + 12) > bytes || (version == kProjectVersion && bytes < kProjectBytes))
        problem("project.mt is cut short");
    else
        line("  Format %d, saved by firmware %d.%d.%d%s", version, io[4], io[5], io[6], version < kProjectVersion ? ". Older: it is converted when it is opened" : "");
    projectVersion = static_cast<uint16_t>(version);
    if (isArchive(fs, project))
        line("  This is an archive: use Restore, so that its wavetables and banks are found");
}

void ProjectJob::checkPattern()
{
    snprintf(path, sizeof(path), "%.200s/patterns/pattern_%02d.mtp", project, at++);
    auto [isOpen, file] = fs->openFile(path, FileSystem::kRead);
    if (!isOpen)
    {
        if (fs->exists(path))
            problem("pattern %d can't be read", at - 1);
        return; // empty patterns have no file
    }
    const uint32_t bytes = static_cast<uint32_t>(fs->getFileSize(file));
    const int32_t got = fs->readFile(io, kFileHeader, file);
    uint8_t last;
    const bool whole = bytes > 0 && fs->seekFile(bytes - 1, file) && fs->readFile(&last, 1, file) == 1;
    fs->closeFile(file);
    found.patterns++;
    PatternFileValidation::Layout layout;
    if (got != static_cast<int32_t>(kFileHeader) || !whole || !PatternFileValidation::resolveLayout(io[8], u16(io + 12), bytes, layout))
        problem("pattern %d is damaged", at - 1);
}

void ProjectJob::listInstruments()
{
    memset(instrumentKind, 0, sizeof(instrumentKind));
    snprintf(path, sizeof(path), "%.240s/instruments", project);
    if (!fs->nesDir_open(path))
        return;
    char name[kMaxFilePathLen + 1];
    uint8_t isDir, isHidden;
    uint32_t bytes;
    while (fs->nesDir_readItem(name, &isDir, &isHidden, &bytes))
    {
        const size_t n = strlen(name);
        if (isDir || n < 5 || name[0] == '.')
            continue;
        const bool pti = strcasecmp(name + n - 4, ".pti") == 0, mti = strcasecmp(name + n - 4, ".mti") == 0;
        char* end = name;
        const long number = pti ? strtol(name, &end, 10) : mti && strncasecmp(name, "instrument_", 11) == 0 ? strtol(name + 11, &end, 10) : 0;
        if ((!pti && !mti) || end == name || number < 1 || number > kInstruments || (pti && *end != ' '))
            continue;
        if (pti && instrumentKind[number - 1] == 1)
        {
            line("  Note     instrument %ld has two files, the Tracker uses one of them", number);
            found.notes++;
        }
        if (mti && instrumentKind[number - 1] == 1)
            continue; // the new kind comes first
        instrumentKind[number - 1] = pti ? 1 : 2;
        polystrncpy(instrumentName[number - 1], name, sizeof(instrumentName[0]));
    }
    fs->nesDir_close();
}

void ProjectJob::checkInstrument()
{
    if (instrumentKind[at] == 0)
        return;
    found.instruments++;
    snprintf(path, sizeof(path), "%.160s/instruments/%s", project, instrumentName[at]);
    auto [isOpen, file] = fs->openFile(path, FileSystem::kRead);
    if (!isOpen)
        return problem("instrument %d can't be read (%s)", at + 1, instrumentName[at]);
    const uint32_t bytes = static_cast<uint32_t>(fs->getFileSize(file));
    const int32_t got = fs->readFile(io, 1024, file);
    uint8_t last;
    const bool whole = bytes > 0 && fs->seekFile(bytes - 1, file) && fs->readFile(&last, 1, file) == 1;
    fs->closeFile(file);
    InstrumentFileValidation::Result v;
    if (got < 0 || !whole || !InstrumentFileValidation::validate(io, got, bytes, kInstrumentBytes, kInstrumentVersion, v))
        return problem("instrument %d is damaged (%s)", at + 1, instrumentName[at]);
    const uint8_t* const p = io + kFileHeader;
    if (p[0] == 0)
        return;
    const uint32_t frames = u32(p + kLengthAt);
    uint32_t audio = bytes - v.dataOffset;
    if (instrumentKind[at] == 2) // before 1.3 the audio was a WAV file of its own
    {
        snprintf(path, sizeof(path), "%.200s/samples/instr%02d.wav", project, at + 1);
        audio = fs->exists(path) ? static_cast<uint32_t>(fs->getFileSize(path)) : 0;
        audio = audio > 44 ? audio - 44 : 0;
    }
    found.audio += audio;
    found.streamed += p[kStreamAt] == 'S';
    if (p[kStreamAt - 1] == 'M' && !hasMoreSlices(at, p[kStreamAt - 3] | p[kStreamAt - 2] << 8)) // MoreSlices.h; p is not valid any more
        problem("instrument %d: its slices 49 to 64 are missing or damaged", at + 1);
    if (frames > 0 && audio == 0)
        problem("instrument %d has no audio (%s)", at + 1, instrumentName[at]);
    else if (static_cast<uint64_t>(frames) * 2 > audio)
        problem("instrument %d: %lu of %lu KB of its audio are there (%s)", at + 1, static_cast<unsigned long>(audio / 1024),
                static_cast<unsigned long>(frames / 512), instrumentName[at]);
}

// MoreSlices.cpp: a head of 12 bytes with a sum (FNV) of the entries, 40 bytes each, which begin with the instrument and its count
bool ProjectJob::hasMoreSlices(int instrument, int check)
{
    snprintf(path, sizeof(path), "%.200s/patterns/twistedSlices", project);
    auto [isOpen, file] = fs->openFile(path, FileSystem::kRead);
    if (!isOpen)
        return false;
    constexpr uint32_t kHead = 12, kEntry = 40, kMost = kHead + 144 * kEntry;
    static_assert(kMost <= kIoBytes);
    const uint32_t bytes = static_cast<uint32_t>(fs->getFileSize(file));
    const bool read = bytes >= kHead && bytes <= kMost && fs->readFile(io, bytes, file) == static_cast<int32_t>(bytes);
    fs->closeFile(file);
    if (!read || memcmp(io, "TWSL", 4) != 0 || io[4] != 1 || bytes != kHead + io[5] * kEntry)
        return false;
    uint32_t sum = 2166136261u;
    for (uint32_t i = kHead; i < bytes; i++)
        sum = (sum ^ io[i]) * 16777619u;
    bool there = false;
    for (uint32_t i = kHead; i < bytes; i += kEntry)
        if (io[i] == instrument && io[i + 1] > 48 && io[i + 1] <= 64)
        {
            uint16_t others[16];
            memcpy(others, io + i + 8, sizeof(others));
            there |= MoreSlices::checkOf(io[i + 1], others) == check;
        }
    return there && sum == u32(io + 8);
}

// A patch file: field 1 the synth's number, then one field 6 for each parameter, which holds a float or, if not set, nothing
bool ProjectJob::readPatch(const char* file, int, int& type, int& count)
{
    auto [isOpen, h] = fs->openFile(file, FileSystem::kRead);
    if (!isOpen)
        return false;
    const uint32_t bytes = static_cast<uint32_t>(fs->getFileSize(h));
    const bool read = bytes > 1 && bytes <= kIoBytes && fs->readFile(io, bytes, h) == static_cast<int32_t>(bytes);
    fs->closeFile(h);
    if (!read)
        return false;
    memset(set, 0, sizeof(set));
    memset(place, 0, sizeof(place));
    type = -1;
    count = 0;
    uint32_t i = 0;
    const auto number = [&](uint32_t& v)
    {
        v = 0;
        for (int shift = 0; i < bytes && shift < 35; shift += 7)
        {
            const uint8_t b = io[i++];
            v |= static_cast<uint32_t>(b & 127) << (shift & 31);
            if (b < 128)
                return true;
        }
        return false;
    };
    while (i < bytes)
    {
        uint32_t key, n;
        if (!number(key))
            return false;
        switch (key & 7)
        {
            case 0:
                if (!number(n))
                    return false;
                if (key >> 3 == 1)
                    type = static_cast<int>(n);
                break;
            case 5: i += 4; break;
            case 1: i += 8; break;
            case 2:
                if (!number(n) || n > bytes - i)
                    return false;
                if (key >> 3 == 6)
                {
                    if (count < project_engines::kMaxParams && n >= 5 && io[i] == 0x0D)
                    {
                        memcpy(&value[count], io + i + 1, 4);
                        set[count] = value[count] == value[count]; // not a number: not set
                        place[count] = static_cast<uint16_t>(i + 1);
                    }
                    count++;
                }
                i += n;
                break;
            default: return false;
        }
        if (i > bytes)
            return false;
    }
    count = std::min(count, project_engines::kMaxParams);
    return type >= 0;
}

void ProjectJob::checkPatch(int part)
{
    snprintf(path, sizeof(path), "%.240s/%d.patch", project, part);
    engineType[part] = -1;
    if (!fs->exists(path))
    {
        if (projectVersion == kProjectVersion)
            line("  Synth %d: no patch saved", part + 1);
        return;
    }
    int type, count;
    if (!readPatch(path, part, type, count))
        return problem("the patch of synth part %d is damaged", part + 1);
    engineType[part] = type;
    const char* const engine = project_engines::engineName(type);
    if (engine == nullptr)
        return problem("synth part %d needs a synth that this firmware doesn't have (number %d). Its patch is kept", part + 1, type);
    int n = project_engines::find(fs, type, value, set, count, ref + refs, project_engines::kMaxRefs - refs);
    n = believeRecord(part, type, count, n);
    line("  Synth %d: %s%s", part + 1, engine, n > 0 ? ", needs from this card:" : "");
    for (int i = refs; i < refs + n; i++)
    {
        ref[i].part = static_cast<uint8_t>(part);
        const char* const name = ref[i].kind == Kind::kTable && ref[i].path[0] ? ref[i].path : ref[i].name;
        if (ref[i].here)
        {
            line("             %s%s", name, soundAt[i].at != 0 && !onThisCard(i) ? " (only in the project, not in this card's banks)" : "");
            found.assets++;
            continue;
        }
        found.missing++;
        line("  MISSING  %s", name);
    }
    refs += n;
}

// TG-119: the wavetables of a synth's sound that was frozen. Its banks and presets are in its own record, which is the project's
void ProjectJob::checkFrozen(int slot)
{
    char file[32];
    snprintf(file, sizeof(file), "patterns/frozen_%d.sounds", slot + 1);
    if (!FileOpsWorker::joinPath(project, file, other, sizeof(other)))
        return;
    const auto health = project_sounds::best(fs, other, path, sizeof(path));
    if (health == project_sounds::Health::kNone)
        return;
    const auto* const was = reinterpret_cast<project_sounds::Entry*>(io);
    const int all = health == project_sounds::Health::kGood ? project_sounds::load(fs, path, reinterpret_cast<project_sounds::Entry*>(io), project_sounds::kMost) : -1;
    if (all < 0)
        return problem("the sounds of freeze %d are damaged. Its notes and its sample are whole", slot + 1);
    const int first = refs;
    for (int i = 0; i < all; i++)
    {
        const Ref& r = was[i].ref;
        bool there = r.kind != Kind::kTable || r.path[0] == '\0';
        for (int k = 0; k < refs && !there; k++)
            there = ref[k].kind == Kind::kTable && strcasecmp(ref[k].path, r.path) == 0 && (ref[k].bytes == r.bytes ? ref[k].mark == r.mark : false);
        if (there)
            continue;
        if (refs >= project_engines::kMaxRefs)
        {
            problem("more wavetables in frozen sounds than can be followed, from freeze %d on", slot + 1);
            break;
        }
        soundAt[refs].at = 0;
        ref[refs] = r;
        ref[refs++].part = kFrozenPart;
    }
    for (int i = first; i < refs; i++) // the buffer is free now
    {
        Ref& r = ref[i];
        int id = 0;
        const auto fit = project_sounds::findTable(fs, r, false, io, id);
        r.here = fit == project_sounds::Table::kFound && r.bytes != 0;
        if (const char* const now = r.here ? twisted_tables::path(id) : nullptr; now != nullptr)
            snprintf(r.path, sizeof(r.path), "%s", now);
        r.here ? found.assets++ : found.missing++;
        line(r.here ? "             %s (freeze %d)" : "  MISSING  %s (freeze %d)", r.path, slot + 1);
    }
}

// TG-177: what the project wrote down of its sounds, if its patch is still as it was then. The number in the patch may be another
// sound's by now, or on this card. Returns how many refs the part has
int ProjectJob::believeRecord(int part, int type, int count, int n)
{
    using project_sounds::Entry;
    static_assert(kIoBytes >= project_sounds::kMost * sizeof(Entry));
    for (int i = refs; i < refs + n; i++)
        soundAt[i].at = 0;
    if (!FileOpsWorker::joinPath(project, project_sounds::kFileName, other, sizeof(other)))
        return n;
    const auto health = project_sounds::best(fs, other, path, sizeof(path));
    if (health == project_sounds::Health::kNone)
        return n;
    Entry* const was = reinterpret_cast<Entry*>(io); // the patch file in it is read already
    const int all = health == project_sounds::Health::kGood ? project_sounds::load(fs, path, was, project_sounds::kMost) : -1;
    if (all < 0)
    {
        if (!recordDamaged)
            problem("the project's record of its sounds is damaged. The sounds at their places on this card may be others");
        recordDamaged = true;
        return n;
    }
    snprintf(soundFile, sizeof(soundFile), "%s", path + strlen(other));
    int mine = 0;
    for (int i = 0; i < all; i++)
    {
        const Entry& e = was[i];
        if (e.ref.part != part)
            continue;
        const int p = e.ref.param;
        const bool same = p < count && ((set[p] == e.isSet && (!e.isSet || value[p] == e.raw)) ||
                                        (e.hadBefore && set[p] == e.beforeSet && (!e.beforeSet || value[p] == e.before)));
        if (e.type != type || !same || refs + mine >= project_engines::kMaxRefs)
            return n; // changed since, by other firmware
        mine++;
    }
    if (mine == 0)
        return n;
    for (int i = 0, k = refs; i < all; i++)
        if (was[i].ref.part == part)
        {
            ref[k] = was[i].ref;
            soundAt[k].at = was[i].at;
            soundAt[k].bytes = was[i].ref.kind != Kind::kTable && was[i].ref.here ? project_engines::contentBytes(was[i].ref.kind) : 0;
            if (ref[k].kind == Kind::kTable && ref[k].path[0] != '\0')
            {
                // the file itself is on the card, not in the project
                int id = 0;
                const auto t = project_sounds::findTable(fs, ref[k], true, io + 8 * 1024, id);
                ref[k].here = ref[k].bytes != 0 && t == project_sounds::Table::kFound;
                if (ref[k].here)
                    snprintf(ref[k].path, sizeof(ref[k].path), "%s", twisted_tables::path(id));
                else if (t == project_sounds::Table::kChanged)
                    line("  Note     %s is another file now than the one this project was made with", ref[k].path);
            }
            k++;
        }
    return mine;
}

// The content of a bank, preset or voice, into io: the project's own, or what the card has at the place
bool ProjectJob::soundOf(int i)
{
    const Ref& r = ref[i];
    if (soundAt[i].at == 0)
        return project_engines::content(r.kind, r.value, io);
    char file[kMaxFilePathLen + 1];
    if (!FileOpsWorker::joinPath(project, project_sounds::kFileName, file, sizeof(file) - sizeof(soundFile)))
        return false;
    strcat(file, soundFile);
    auto [isOpen, h] = fs->openFile(file, FileSystem::kRead);
    if (!isOpen)
        return false;
    const bool ok = fs->seekFile(soundAt[i].at, h) && fs->readFile(io, soundAt[i].bytes, h) == static_cast<int32_t>(soundAt[i].bytes);
    fs->closeFile(h);
    return ok;
}
bool ProjectJob::onThisCard(int i) { return soundOf(i) && project_engines::findContent(ref[i].kind, io, ref[i].value) >= 0; }

void ProjectJob::verdict()
{
    char bytes[16];
    size(found.audio, bytes, sizeof(bytes));
    line("  %d patterns, %d instruments (%d streamed), %s of audio, all inside the project's own folder", found.patterns, found.instruments, found.streamed, bytes);
    const int bad = found.problems + found.missing;
    projectsBad += bad > 0;
    if (bad > 0)
        line("  => %d damaged or incompatible, %d missing\r\n", found.problems, found.missing);
    else if (found.assets > 0)
        line("  => Complete on this card. To move it to another one: Collect All (%d more files)\r\n", found.assets);
    else
        line("  => Complete. Its folder is all it needs\r\n");
    if (op == Op::kCheckAll)
    {
        work = Work::kNextProject;
        return;
    }
    if (collects() || op == Op::kBackup || op == Op::kBackupAll)
    {
        work = Work::kMeasure;
        begin(tree, project);
        return;
    }
    snprintf(first, sizeof(first), "%.32s: %s", nameOf(project), bad == 0 ? "complete" : found.problems == 0 ? "something is missing" : "has problems");
    if (bad > 0)
        snprintf(second, sizeof(second), "%d damaged, %d missing", found.problems, found.missing);
    else if (found.assets > 0)
        snprintf(second, sizeof(second), "For another card: Collect All (%d files)", found.assets);
    else
        snprintf(second, sizeof(second), "Its folder is all it needs");
    finish();
}

//====================================================================================================== TG-160, 161: Collect All & Save
bool ProjectJob::assetPath(const Ref& r, char* to, int bytes) const
{
    int n;
    if (r.kind == Kind::kTable)
        n = snprintf(to, bytes, "%s/%s/%s", kAssets, kTables, r.path);
    else
        n = snprintf(to, bytes, "%s/%s/%s_%08lx.bin", kAssets, r.kind == Kind::kVoice ? "DX7" : "Crafty", project_engines::kindName(r.kind), static_cast<unsigned long>(r.mark));
    return n > 0 && n < bytes;
}

void ProjectJob::writeHead(const char* what)
{
    entry("twisted project %s\t%d", what, kFormat);
    entry("project\t%s\t%s", nameOf(ownPath()), ownPath());
    entry("firmware\t%s\t%d", host.firmware, projectVersion);
    entry("size\t%d\t%llu", fileCount, static_cast<unsigned long long>(total / (work == Work::kBeginBackup ? 3 : 2)));
    for (int i = 0; i < 3; i++)
        if (engineType[i] >= 0)
            entry("synth\t%d\t%d\t%s", i, engineType[i], project_engines::engineName(engineType[i]) ? project_engines::engineName(engineType[i]) : "unknown");
    for (int i = 0; i < refs; i++)
    {
        Ref& r = ref[i];
        if (r.kind != Kind::kTable && r.here) // known by its content from here on
        {
            if (!soundOf(i))
                return fail("Can't read a sound of the project", r.name);
            r.bytes = project_engines::contentBytes(r.kind);
            r.mark = crcOf(0, io, r.bytes);
        }
        entry("needs\t%d\t%d\t%s\t%ld\t%d\t%d\t%lu\t%08lx\t%s\t%s\t%08lx", r.part, r.param, project_engines::kindName(r.kind), static_cast<long>(r.value),
              r.here, r.fromPreset, static_cast<unsigned long>(r.bytes), static_cast<unsigned long>(r.mark), r.path, r.name, static_cast<unsigned long>(r.whole));
    }
}

void ProjectJob::stepCollect()
{
    uint32_t bytes = 0;
    switch (work)
    {
        case Work::kMeasure:
            for (int i = 0; i < 8; i++)
            {
                const Entry e = next(tree, bytes);
                if (e == Entry::kError)
                    return fail("Can't read a folder", tree.below);
                if (e == Entry::kFolder && strcasecmp(tree.below, kAssets) == 0)
                    leave(tree); // of an older archive
                else if (e == Entry::kFolder)
                    needed += cluster;
                else if (e == Entry::kFile && strcasecmp(tree.below, kManifest) != 0)
                {
                    total += bytes;
                    needed += onCard(bytes);
                    fileCount++;
                }
                if (e != Entry::kEnd)
                    continue;
                for (int k = 0; k < refs; k++)
                {
                    if (!ref[k].here)
                        continue;
                    const uint32_t content = ref[k].kind == Kind::kTable ? ref[k].bytes : project_engines::contentBytes(ref[k].kind);
                    total += content;
                    needed += onCard(content) + 2ull * cluster;
                    fileCount++;
                }
                if (op == Op::kBackup || op == Op::kBackupAll) // how much of it is new is not known yet
                {
                    total *= 3;
                    work = Work::kBeginBackup;
                    return;
                }
                needed += 64 * 1024 + 8ull * cluster;
                uint64_t free = 0;
                if (fs->getFreeSpace(free, cluster) && needed > free)
                    return fail("Not enough space on the card");
                char mb[16];
                size(total, mb, sizeof(mb));
                snprintf(first, sizeof(first), "Collect %d files, %s?", fileCount, mb);
                if (found.problems > 0)
                    snprintf(second, sizeof(second), "%d damaged, %d missing: see Check Project", found.problems, found.missing);
                else if (found.missing > 0)
                    snprintf(second, sizeof(second), "%d files are missing: see Check Project", found.missing);
                else
                    snprintf(second, sizeof(second), "All that it needs is here");
                total *= 2; // read again after writing
                if (op == Op::kCollect)
                    state = State::kAsk;
                work = Work::kBeginArchive;
                return;
            }
            break;

        case Work::kBeginArchive:
        {
            snprintf(titleText, sizeof(titleText), "Collecting %.28s...", nameOf(project));
            if (!fs->exists(kArchiveFolder))
                fs->mkdir(0, kArchiveFolder);
            if (!FileOpsWorker::numberedPath(fs, kArchiveFolder, nameOf(project), target, sizeof(target)))
                return fail("No number left: delete old archives");
            char making[kMaxFilePathLen + 1];
            if (!FileRecovery::besideTarget(target, FileRecovery::kPartName, making) || !FileRecovery::begin(fs, FileRecovery::Step::kCopy, target))
                return fail("Can't write on the card");
            polystrncpy(part, making, sizeof(part));
            if (!fs->mkdir(0, part))
                return fail("Can't write on the card");
            FileOpsWorker::joinPath(part, kManifest, path, sizeof(path));
            auto [isOpen, file] = fs->openFile(path, FileSystem::kWriteCreateNew);
            if (!isOpen)
                return fail("Can't write on the card");
            manifest = file;
            writeHead("archive");
            if (state != State::kRunning || work != Work::kBeginArchive)
                return;
            begin(tree, project);
            at = 0;
            path[0] = '\0';
            fileCount = 0;
            work = Work::kTree;
            break;
        }
        case Work::kTree:
        {
            if (path[0] != '\0') // the one before is there
            {
                if (strcmp(path, "project.mt") == 0 && !tellArchive())
                    return fail("Can't write on the card");
                entry("file\t%08lx\t%lu\t%s", static_cast<unsigned long>(fileCrc), static_cast<unsigned long>(fileSize), path);
                fileCount++;
                path[0] = '\0';
                break;
            }
            const Entry e = next(tree, bytes);
            if (e == Entry::kError)
                return fail("Can't read a folder", tree.below);
            if (e == Entry::kEnd)
            {
                work = Work::kAssets;
                break;
            }
            if (e == Entry::kFolder)
            {
                if (strcasecmp(tree.below, kAssets) == 0)
                    leave(tree);
                break;
            }
            if (strcasecmp(tree.below, kManifest) == 0)
                break;
            char from[kMaxFilePathLen + 1];
            if (!FileOpsWorker::joinPath(project, tree.below, from, sizeof(from)) || !FileOpsWorker::joinPath(part, tree.below, other, sizeof(other)))
                return fail("A path is too long", tree.below);
            polystrncpy(path, tree.below, sizeof(path));
            copy(from, other, false, 0);
            break;
        }
        case Work::kAssets: collectAsset(); break;
        case Work::kEndArchive:
        {
            entry("end\t%08lx\t%d", static_cast<unsigned long>(manifestCrc), fileCount);
            if (state != State::kRunning)
                return;
            fs->closeFile(manifest);
            manifest = nullptr;
            if (!FileRecovery::takePlace(fs, part, target))
                return fail("Can't write on the card");
            part[0] = '\0';
            FileRecovery::end(fs);
            snprintf(first, sizeof(first), "Archive made: %.40s", nameOf(target));
            if (found.problems + found.missing > 0)
                snprintf(second, sizeof(second), "Not complete: %d damaged, %d missing", found.problems, found.missing);
            else
                snprintf(second, sizeof(second), "Complete, every file checked");
            projectDone();
            break;
        }
        default: break;
    }
}

//====================================================================================================== TG-168, 169: backups
bool ProjectJob::poolFile(uint32_t crc, uint32_t bytes, char* to, int size) const
{
    const int n = snprintf(to, size, "%s/Files/%08lx_%lu", pool, static_cast<unsigned long>(crc), static_cast<unsigned long>(bytes));
    return n > 0 && n < size;
}
bool ProjectJob::sourceOf(const char* below, uint32_t crc, uint32_t bytes, char* to, int size) const
{
    return pool[0] != '\0' ? poolFile(crc, bytes, to, size) : FileOpsWorker::joinPath(project, below, to, size);
}
bool ProjectJob::assetFile(int i, char* to, int size) const
{
    char below[kMaxFilePathLen + 1];
    return assetPath(ref[i], below, sizeof(below)) && sourceOf(below, assetCrc[i], assetBytes[i], to, size);
}

// `from` was read, fileCrc and fileSize are its own: into the pool, if it isn't there. Read again and compared before it gets its name
void ProjectJob::intoPool(const char* from)
{
    char making[kMaxFilePathLen + 1];
    if (!poolFile(fileCrc, fileSize, other, sizeof(other)) || !FileRecovery::besideTarget(other, FileRecovery::kPartName, making))
        return fail("A path is too long", from);
    if (phase == 1)
    {
        if (fs->exists(other) && fs->getFileSize(other) == fileSize)
        {
            moved += 2ull * fileSize;
            phase = 3;
            return;
        }
        phase = 2;
        added++;
        addedBytes += fileSize;
        if (!FileRecovery::begin(fs, FileRecovery::Step::kCopy, other))
            return fail("Can't write on the card");
        return copy(from, making, true, fileCrc);
    }
    const bool ok = FileRecovery::takePlace(fs, making, other); // one of another length there: cut by something else
    FileRecovery::end(fs, ok);
    if (!ok)
        return fail("Can't write on the card");
    phase = 3;
}

// one folder for each project, by its place below Projects: two may have the same name
bool ProjectJob::setPool()
{
    const char* below = isBelow(ownPath(), kProjectFolder) ? ownPath() + strlen(kProjectFolder) + 1 : ownPath();
    const int n = snprintf(pool, sizeof(pool), "%s/%s", kBackupFolder, below);
    for (char* c = pool + strlen(kBackupFolder) + 1; *c != '\0'; c++)
        if (*c == '/')
            *c = '~';
    while (strlen(pool) < sizeof(pool) - 40 && FileOpsWorker::isProject(fs, pool)) // a copy of the project, made by hand: not ours
        strcat(pool, "~");
    return n >= 0 && n <= static_cast<int>(sizeof(pool)) - 40 && strlen(pool) < sizeof(pool) - 40;
}

void ProjectJob::stepBackup()
{
    char from[kMaxFilePathLen + 1];
    const auto listed = [this]
    {
        entry("file\t%08lx\t%lu\t%s", static_cast<unsigned long>(fileCrc), static_cast<unsigned long>(fileSize), path);
        listCrc = crcOf(listCrc, path, static_cast<uint32_t>(strlen(path)));
        const uint32_t both[2] = { fileCrc, fileSize };
        listCrc = crcOf(listCrc, both, sizeof(both));
        fileCount++;
        path[0] = '\0';
        phase = 0;
    };
    switch (work)
    {
        case Work::kBeginBackup:
        {
            snprintf(titleText, sizeof(titleText), "Backing up %.28s...", nameOf(ownPath()));
            if (!setPool())
                return fail("A path is too long");
            FileOpsWorker::joinPath(pool, "Files/x", other, sizeof(other));
            if (!makeFolders(other))
                return fail("Can't write on the card");
            version = isBackup(fs, pool);
            lastCrc = 0;
            if (version > 0) // its last line
            {
                snprintf(path, sizeof(path), "%.240s/%04d.txt", pool, version);
                auto [isOpen, file] = fs->openFile(path, FileSystem::kRead);
                if (isOpen)
                {
                    const uint32_t bytes = static_cast<uint32_t>(fs->getFileSize(file)), k = std::min<uint32_t>(bytes, 80);
                    char tail[81] = {};
                    if (fs->seekFile(bytes - k, file) && fs->readFile(tail, k, file) == static_cast<int32_t>(k))
                        if (char* f = strstr(tail, "\nend\t"); f != nullptr)
                        {
                            f += 5;
                            (void)field(f);
                            (void)field(f);
                            lastCrc = strtoul(field(f), nullptr, 16);
                        }
                    fs->closeFile(file);
                }
            }
            if (version >= 9999)
                return fail("No number left: delete old backups");
            FileOpsWorker::joinPath(pool, kListName, path, sizeof(path));
            auto [isOpen, file] = fs->openFile(path, FileSystem::kWriteCreateNew);
            if (!isOpen)
                return fail("Can't write on the card");
            manifest = file;
            manifestCrc = 0;
            writeHead("backup");
            if (state != State::kRunning || work != Work::kBeginBackup)
                return;
            begin(tree, project);
            at = added = fileCount = phase = 0;
            addedBytes = 0;
            listCrc = 0;
            path[0] = '\0';
            work = Work::kBackupTree;
            break;
        }
        case Work::kBackupTree:
        {
            if (phase == 3)
                return listed();
            if (phase > 0)
            {
                FileOpsWorker::joinPath(project, path, from, sizeof(from));
                return intoPool(from);
            }
            uint32_t bytes = 0;
            const Entry e = next(tree, bytes);
            if (e == Entry::kError)
                return fail("Can't read a folder", tree.below);
            if (e == Entry::kEnd)
            {
                work = Work::kBackupAssets;
                break;
            }
            if (e == Entry::kFolder)
            {
                if (strcasecmp(tree.below, kAssets) == 0)
                    leave(tree);
                break;
            }
            if (strcasecmp(tree.below, kManifest) == 0)
                break;
            if (!FileOpsWorker::joinPath(project, tree.below, from, sizeof(from)))
                return fail("A path is too long", tree.below);
            polystrncpy(path, tree.below, sizeof(path));
            hashing = true;
            phase = 1;
            check(from, 0);
            break;
        }
        case Work::kBackupAssets:
        {
            if (phase == 3)
                return listed();
            if (phase > 0)
            {
                snprintf(from, sizeof(from), "%s/%.240s", kTables, ref[at - 1].path);
                return intoPool(from);
            }
            while (at < refs && !ref[at].here)
                at++;
            if (at >= refs)
            {
                work = Work::kEndBackup;
                break;
            }
            const int mine = at++;
            const Ref& r = ref[mine];
            char below[kMaxFilePathLen + 1];
            if (!assetPath(r, below, sizeof(below)))
                return fail("A path is too long", r.name);
            for (int k = 0; k < mine; k++)
                if (ref[k].here && assetPath(ref[k], from, sizeof(from)) && strcmp(from, below) == 0)
                    return; // two parts play the same
            polystrncpy(path, below, sizeof(path));
            if (r.kind == Kind::kTable)
            {
                snprintf(from, sizeof(from), "%s/%.240s", kTables, r.path);
                hashing = true;
                phase = 1;
                check(from, 0);
                break;
            }
            // small, and in memory
            fileSize = project_engines::contentBytes(r.kind);
            char making[kMaxFilePathLen + 1];
            bool ok = soundOf(mine);
            fileCrc = ok ? crcOf(0, io, fileSize) : 0;
            ok = ok && poolFile(fileCrc, fileSize, other, sizeof(other)) && FileRecovery::besideTarget(other, FileRecovery::kPartName, making);
            if (ok && fs->exists(other) && fs->getFileSize(other) == fileSize)
                return listed();
            ok = ok && FileRecovery::begin(fs, FileRecovery::Step::kCopy, other);
            if (ok)
            {
                auto [isOpen, file] = fs->openFile(making, FileSystem::kWriteCreateNew);
                ok = isOpen && fs->writeFile(io, fileSize, file) == static_cast<int32_t>(fileSize);
                if (isOpen)
                    fs->closeFile(file);
            }
            if (!ok)
                return fail("Can't write on the card");
            added++;
            addedBytes += fileSize;
            phase = 2;
            check(making, fileCrc);
            break;
        }
        case Work::kEndBackup:
        {
            entry("end\t%08lx\t%d\t%08lx", static_cast<unsigned long>(manifestCrc), fileCount, static_cast<unsigned long>(listCrc));
            if (state != State::kRunning || work != Work::kEndBackup)
                return;
            fs->closeFile(manifest);
            manifest = nullptr;
            char making[kMaxFilePathLen + 1], mb[16];
            FileOpsWorker::joinPath(pool, kListName, making, sizeof(making));
            if (version > 0 && listCrc == lastCrc)
            {
                fs->remove(making);
                snprintf(first, sizeof(first), "%.36s has not changed", nameOf(ownPath()));
                snprintf(second, sizeof(second), "Backup %d is up to date", version);
                pool[0] = '\0';
                return projectDone();
            }
            snprintf(other, sizeof(other), "%.240s/%04d.txt", pool, version + 1);
            const bool ok = FileRecovery::begin(fs, FileRecovery::Step::kCopy, other) && FileRecovery::takePlace(fs, making, other);
            FileRecovery::end(fs, ok);
            if (!ok)
                return fail("Can't write on the card");
            size(addedBytes, mb, sizeof(mb));
            snprintf(first, sizeof(first), "Backup %d of %.36s", version + 1, nameOf(ownPath()));
            if (found.problems + found.missing > 0)
                snprintf(second, sizeof(second), "Not complete: %d damaged, %d missing", found.problems, found.missing);
            else
                snprintf(second, sizeof(second), "%d new file%s, %s, on this card", added, added == 1 ? "" : "s", mb);
            pool[0] = '\0';
            projectDone();
            break;
        }
        default: break;
    }
}

// The archive can be opened as it is: its project file must not lead back to the original
bool ProjectJob::tellArchive()
{
    host.tellPath(part, target);
    auto [isOpen, file] = fs->openFile(copyTo, FileSystem::kRead);
    if (!isOpen)
        return false;
    fileSize = static_cast<uint32_t>(fs->getFileSize(file));
    fileCrc = 0;
    bool ok = true;
    for (uint32_t done = 0; done < fileSize && ok;)
    {
        const int32_t got = fs->readFile(io, kIoBytes, file);
        ok = got > 0;
        fileCrc = ok ? crcOf(fileCrc, io, static_cast<uint32_t>(got)) : 0;
        done += ok ? static_cast<uint32_t>(got) : 0;
    }
    fs->closeFile(file);
    return ok;
}

// TG-172. Nothing is ever deleted by itself: the player highlights the oldest backup that is to stay, and is asked.
// Lists go first, then the files that no list names any more: a power cut leaves files too many, never one too few
void ProjectJob::stepTidy()
{
    struct Held
    {
        uint32_t crc, bytes;
    };
    Held* const held = reinterpret_cast<Held*>(io);
    constexpr int kMostHeld = (kIoBytes - kIoBytes / 8) / sizeof(Held);
    uint8_t* const used = io + kMostHeld * sizeof(Held); // a bit for each: a list that stays names it
    uint8_t* const named = used + kIoBytes / 16; // a bit for each number up to 9999
    static_assert(kMostHeld / 8 <= static_cast<int>(kIoBytes / 16) && 10000 / 8 <= kIoBytes / 16);
    const auto hasName = [named](int number) { return number <= 9999 && (named[number / 8] >> (number % 8) & 1); };
    const auto isLess = [](const Held& a, const Held& b) { return a.crc != b.crc ? a.crc < b.crc : a.bytes < b.bytes; };
    char mb[16], freed[16];
    switch (work)
    {
        case Work::kTidyFiles: // all at once: 4 bytes of a folder's sector for each name
        {
            FileOpsWorker::joinPath(pool, "Files", other, sizeof(other));
            if (!fs->nesDir_open(other))
                return fail("Can't read a folder", "Files");
            char name[kMaxFilePathLen + 1];
            uint8_t isDir, isHidden;
            uint32_t bytes;
            while (fs->nesDir_readItem(name, &isDir, &isHidden, &bytes))
            {
                char* end;
                const uint32_t crc = strtoul(name, &end, 16);
                if (isDir || end != name + 8 || *end != '_')
                    continue;
                if (fileCount < kMostHeld)
                    held[fileCount] = { crc, static_cast<uint32_t>(strtoul(end + 1, nullptr, 10)) };
                fileCount++;
                total += bytes;
            }
            fs->nesDir_close();
            memset(used, 0, kIoBytes / 8);
            if (!fs->nesDir_open(pool)) // TG-180: those with a name stay
                return fail("Can't read a folder", nameOf(pool));
            while (fs->nesDir_readItem(name, &isDir, &isHidden, &bytes))
                if (const int number = isDir ? 0 : namedNumber(name); number > 0)
                    named[number / 8] |= 1 << (number % 8);
            fs->nesDir_close();
            if (at > 0 && fileCount > kMostHeld)
                return fail("Too many files for this", "Delete the whole folder instead");
            if (at > 0)
                std::sort(held, held + fileCount, isLess);
            projectCount = 1; // the number that is looked for
            work = Work::kTidyLists;
            break;
        }
        case Work::kTidyLists:
        {
            if (manifest != nullptr)
            {
                for (int i = 0; i < 64; i++)
                {
                    if (!nextLine())
                        return; // damaged or cut: nothing is deleted
                    char* f = text;
                    const char* const what = field(f);
                    if (strcmp(what, "end") == 0)
                    {
                        if (strtoul(field(f), nullptr, 16) != manifestCrc)
                            return fail("A list is damaged. Nothing deleted", nameOf(path));
                        fs->closeFile(manifest);
                        manifest = nullptr;
                        return;
                    }
                    if (strcmp(what, "file") != 0)
                        continue;
                    Held h;
                    h.crc = strtoul(field(f), nullptr, 16);
                    h.bytes = strtoul(field(f), nullptr, 10);
                    const Held* const there = std::lower_bound(held, held + fileCount, h, isLess);
                    if (there != held + fileCount && there->crc == h.crc && there->bytes == h.bytes)
                        used[(there - held) / 8] |= 1 << ((there - held) % 8);
                }
                return;
            }
            for (int i = 0; i < 64 && projectCount <= version; i++)
            {
                const int number = projectCount++;
                snprintf(path, sizeof(path), "%.240s/%04d.txt", pool, number);
                if (!fs->exists(path))
                    continue;
                if (at == 0 || (number < at && !hasName(number)))
                {
                    added++; // would go
                    continue;
                }
                projectsBad++; // stays
                auto [isOpen, file] = fs->openFile(path, FileSystem::kRead);
                if (!isOpen)
                    return fail("Can't read a list. Nothing deleted", nameOf(path));
                manifest = file;
                manifestCrc = bufferAt = bufferFill = 0;
                return;
            }
            if (projectCount <= version)
                return;
            size(total, mb, sizeof(mb));
            if (at == 0)
            {
                snprintf(first, sizeof(first), "%d backup%s of %.32s, %s", added, added == 1 ? "" : "s", nameOf(pool), mb);
                snprintf(second, sizeof(second), "All on this card: copy them to a computer too");
                pool[0] = '\0';
                state = State::kDone;
                return;
            }
            for (int i = 0; i < fileCount; i++)
                addedBytes += used[i / 8] >> (i % 8) & 1 ? 0 : held[i].bytes;
            size(addedBytes, freed, sizeof(freed));
            if (added == 0 && addedBytes == 0)
            {
                snprintf(first, sizeof(first), "Nothing is older than backup %d", at);
                snprintf(second, sizeof(second), "%d stay, %s", projectsBad, mb);
                pool[0] = '\0';
                state = State::kDone;
                return;
            }
            snprintf(first, sizeof(first), "Delete %d backup%s older than %d?", added, added == 1 ? "" : "s", at);
            for (int i = 1; i < at; i++)
                named[0] |= hasName(i); // bit 0 is no backup's
            snprintf(second, sizeof(second), named[0] & 1 ? "%d stay, also named ones. Frees %s. No Undo" : "%d stay. %s free again. No Undo", projectsBad, freed);
            snprintf(titleText, sizeof(titleText), "Deleting old backups...");
            projectCount = 1;
            total = moved = 0;
            work = Work::kTidyDelete;
            state = State::kAsk;
            break;
        }
        case Work::kTidyDelete:
        {
            for (int i = 0; i < 16; i++)
            {
                if (projectCount < at)
                {
                    const int number = projectCount++;
                    if (hasName(number))
                        continue;
                    snprintf(path, sizeof(path), "%.240s/%04d.txt", pool, number);
                    if (fs->exists(path) && !fs->remove(path))
                        return fail("Can't write on the card");
                    continue;
                }
                const int k = projectCount - at;
                if (k >= fileCount)
                {
                    size(addedBytes, freed, sizeof(freed));
                    snprintf(first, sizeof(first), "%d old backup%s deleted", added, added == 1 ? "" : "s");
                    snprintf(second, sizeof(second), "%d stay. %s free again", projectsBad, freed);
                    pool[0] = '\0';
                    state = State::kDone;
                    return;
                }
                projectCount++;
                if (used[k / 8] >> (k % 8) & 1)
                    continue;
                if (!poolFile(held[k].crc, held[k].bytes, path, sizeof(path)) || (fs->exists(path) && !fs->remove(path)))
                    return fail("Can't write on the card");
            }
            break;
        }
        default: break;
    }
}

void ProjectJob::collectAsset()
{
    if (path[0] != '\0')
    {
        entry("file\t%08lx\t%lu\t%s", static_cast<unsigned long>(fileCrc), static_cast<unsigned long>(fileSize), path);
        fileCount++;
        path[0] = '\0';
        return;
    }
    while (at < refs && !ref[at].here)
        at++;
    if (at >= refs)
    {
        work = Work::kEndArchive;
        return;
    }
    const int mine = at++;
    const Ref& r = ref[mine];
    char below[kMaxFilePathLen + 1];
    if (!assetPath(r, below, sizeof(below)) || !FileOpsWorker::joinPath(part, below, other, sizeof(other)))
        return fail("A path is too long", r.name);
    if (fs->exists(other))
        return; // two parts play the same
    if (r.kind == Kind::kTable)
    {
        char from[340];
        snprintf(from, sizeof(from), "%s/%s", kTables, r.path);
        copy(from, other, false, 0);
    }
    else
    {
        const uint32_t n = project_engines::contentBytes(r.kind);
        bool ok = soundOf(mine) && makeFolders(other);
        fileCrc = crcOf(0, io, n);
        fileSize = n;
        auto [isOpen, file] = fs->openFile(other, FileSystem::kWriteCreateNew);
        ok = ok && isOpen && fs->writeFile(io, n, file) == static_cast<int32_t>(n);
        if (isOpen)
            fs->closeFile(file);
        if (!ok)
            return fail("Can't write on the card");
        moved += n;
        check(other, fileCrc);
    }
    if (state == State::kRunning)
        polystrncpy(path, below, sizeof(path));
}

//====================================================================================================== TG-162, 163: Verify and Restore
bool ProjectJob::nextLine()
{
    size_t n = 0;
    uint32_t crcBefore = manifestCrc;
    for (;;)
    {
        if (bufferAt >= bufferFill)
        {
            const int32_t got = fs->readFile(buffer, sizeof(buffer), manifest);
            if (got < 0)
            {
                fail("Read error", kManifest);
                return false;
            }
            bufferAt = 0;
            bufferFill = static_cast<uint32_t>(got);
            if (got == 0)
            {
                fail("The archive is not complete", "Its list has no end");
                return false;
            }
        }
        const char c = buffer[bufferAt++];
        if (n < sizeof(text) - 3)
            text[n++] = c;
        else
        {
            fail("The archive's list is damaged");
            return false;
        }
        if (c == '\n')
            break;
    }
    if (strncmp(text, "end\t", 4) != 0)
        manifestCrc = crcOf(crcBefore, text, static_cast<uint32_t>(n));
    while (n > 0 && (text[n - 1] == '\n' || text[n - 1] == '\r'))
        n--;
    text[n] = '\0';
    return true;
}

void ProjectJob::takeRef(char* f)
{
    if (refs >= project_engines::kMaxRefs)
        return;
    Ref r;
    r.part = static_cast<uint8_t>(atoi(field(f)));
    r.param = static_cast<uint16_t>(atoi(field(f)));
    const bool known = project_engines::kindOf(field(f), r.kind);
    r.value = atoi(field(f));
    r.here = atoi(field(f)) != 0;
    r.fromPreset = atoi(field(f)) != 0;
    r.bytes = strtoul(field(f), nullptr, 10);
    r.mark = strtoul(field(f), nullptr, 16);
    snprintf(r.path, sizeof(r.path), "%s", field(f));
    snprintf(r.name, sizeof(r.name), "%s", field(f));
    r.whole = strtoul(field(f), nullptr, 16);
    if (!known || r.part > kFrozenPart || (r.part == kFrozenPart && r.kind != Kind::kTable) || r.param >= project_engines::kMaxParams || r.value < 0 || strstr(r.path, "..") != nullptr || (r.kind == Kind::kTable && r.here && r.path[0] == '\0'))
        return fail("This archive needs newer firmware", r.name);
    newPlace[refs] = -1;
    ref[refs++] = r;
}

void ProjectJob::stepRestore()
{
    switch (work)
    {
        case Work::kManifestHead:
        case Work::kBeginProject:
        {
            if (work == Work::kBeginProject)
            {
                char making[kMaxFilePathLen + 1];
                if (!fs->exists(kProjectFolder))
                    fs->mkdir(0, kProjectFolder);
                if (!FileOpsWorker::numberedPath(fs, kProjectFolder, target, other, sizeof(other)))
                    return fail("No number left: delete old projects");
                polystrncpy(target, other, sizeof(target));
                if (!FileRecovery::besideTarget(target, FileRecovery::kPartName, making) || !FileRecovery::begin(fs, FileRecovery::Step::kCopy, target))
                    return fail("Can't write on the card");
                polystrncpy(part, making, sizeof(part));
                if (!fs->mkdir(0, part))
                    return fail("Can't write on the card");
                snprintf(titleText, sizeof(titleText), "Restoring %.28s...", nameOf(target));
            }
            if (pool[0] != '\0')
                snprintf(path, sizeof(path), "%.240s/%04d.txt", pool, version);
            else
                FileOpsWorker::joinPath(project, kManifest, path, sizeof(path));
            auto [isOpen, file] = fs->openFile(path, FileSystem::kRead);
            if (!isOpen)
                return fail("Can't read the archive");
            manifest = file;
            manifestCrc = bufferAt = bufferFill = 0;
            fileCount = 0;
            if (work == Work::kBeginProject)
            {
                work = Work::kProjectFiles;
                break;
            }
            if (!nextLine())
                return;
            char* f = text;
            if (strcmp(field(f), pool[0] != '\0' ? "twisted project backup" : "twisted project archive") != 0)
                return fail("The archive's list is damaged");
            if (atoi(field(f)) > kFormat)
                return fail("This archive needs newer firmware");
            work = Work::kManifestFiles;
            break;
        }
        case Work::kManifestFiles:
        case Work::kProjectFiles:
        {
            const bool copies = work == Work::kProjectFiles;
            if (!nextLine())
                return;
            char* f = text;
            const char* const what = field(f);
            if (strcmp(what, "file") == 0)
            {
                const uint32_t crc = strtoul(field(f), nullptr, 16), bytes = strtoul(field(f), nullptr, 10);
                const char* const below = field(f);
                char from[kMaxFilePathLen + 1];
                if (below[0] == '\0' || strstr(below, "..") != nullptr || !sourceOf(below, crc, bytes, from, sizeof(from)))
                    return fail("The archive's list is damaged");
                fileCount++;
                if (!copies)
                {
                    char asset[kMaxFilePathLen + 1];
                    for (int i = 0; i < refs; i++)
                        if (ref[i].here && assetPath(ref[i], asset, sizeof(asset)) && strcmp(asset, below) == 0)
                        {
                            assetCrc[i] = crc;
                            assetBytes[i] = bytes;
                        }
                    needed += onCard(bytes) + cluster;
                    check(from, crc);
                    if (state == State::kRunning && fileSize != bytes)
                        fail("A file is damaged", nameOf(from));
                }
                else if (!isBelow(below, kAssets))
                {
                    if (!FileOpsWorker::joinPath(part, below, other, sizeof(other)))
                        return fail("A path is too long", below);
                    copy(from, other, true, crc);
                }
                break;
            }
            if (strcmp(what, "end") == 0)
            {
                const uint32_t crc = strtoul(field(f), nullptr, 16);
                const int files = atoi(field(f));
                if (crc != manifestCrc || files != fileCount)
                    return fail("The archive's list is damaged");
                fs->closeFile(manifest);
                manifest = nullptr;
                if (copies)
                {
                    work = Work::kEndProject;
                    break;
                }
                if (op == Op::kVerify)
                {
                    int gone = 0;
                    for (int i = 0; i < refs; i++)
                        gone += !ref[i].here;
                    if (pool[0] != '\0')
                        snprintf(first, sizeof(first), "Backup %d is whole: %d files", version, fileCount);
                    else
                        snprintf(first, sizeof(first), "The archive is whole: %d files", fileCount);
                    gone > 0 ? snprintf(second, sizeof(second), "%d files were missing when it was made", gone) : snprintf(second, sizeof(second), "All that the project needs is in it");
                    finish();
                    break;
                }
                resolveRefs();
                int fresh = 0, gone = 0;
                for (int i = 0; i < refs; i++)
                {
                    fresh += ref[i].here && newPlace[i] < 0;
                    gone += !ref[i].here;
                }
                uint64_t free = 0;
                if (fs->getFreeSpace(free, cluster) && needed + 512 * 1024 > free)
                    return fail("Not enough space on the card");
                if (pool[0] != '\0')
                    snprintf(first, sizeof(first), "Restore %.32s, backup %d?", target, version);
                else
                    snprintf(first, sizeof(first), "Restore %.32s? %d files", target, fileCount);
                if (gone > 0)
                    snprintf(second, sizeof(second), "%d new for this card, %d missing in the archive", fresh, gone);
                else
                    snprintf(second, sizeof(second), "%d of its sounds are new for this card", fresh);
                total = total * 2; // now the copy and its check
                moved = 0;
                at = 0;
                work = Work::kInstall;
                state = State::kAsk;
                break;
            }
            if (copies)
                break;
            if (strcmp(what, "project") == 0)
            {
                char name[FileOpsWorker::kMaxProjectNameLen + 1];
                polystrncpy(name, field(f), sizeof(name));
                polystrncpy(target, name[0] && strpbrk(name, "/\\:*?\"<>|") == nullptr ? name : "Restored", sizeof(target));
            }
            else if (strcmp(what, "size") == 0)
            {
                (void)field(f);
                total = strtoull(field(f), nullptr, 10);
            }
            else if (strcmp(what, "synth") == 0)
            {
                (void)field(f);
                const int type = atoi(field(f));
                if (project_engines::engineName(type) == nullptr)
                    found.notes++; // told at the end; the patch is restored as it is
            }
            else if (strcmp(what, "needs") == 0)
                takeRef(f);
            break;
        }
        case Work::kInstall:
            if (path[0] == '>') // a wavetable file has arrived under its temporary name
            {
                char making[kMaxFilePathLen + 1];
                FileRecovery::besideTarget(path + 1, FileRecovery::kPartName, making);
                const bool ok = FileRecovery::takePlace(fs, making, path + 1);
                FileRecovery::end(fs, ok);
                if (!ok)
                    return fail("Can't write on the card");
                path[0] = '\0';
            }
            if (at < refs)
                installRef();
            else // banks, presets and voices stay in the project: nothing of the card is rewritten, and no place has to be free
            {
                twisted_tables::rescanNow();
                waited = 0;
                work = Work::kSettle;
            }
            break;
        case Work::kSettle:
            if (project_engines::settled())
            {
                // First the card's list has to know the numbers of the missing ones, too
                if (!reserved)
                {
                    reserved = true;
                    bool any = false;
                    for (int i = 0; i < refs; i++)
                        if (ref[i].kind == Kind::kTable && !ref[i].here && ref[i].path[0] != '\0')
                            any |= twisted_tables::reserve(ref[i].path) > 0;
                    if (any)
                    {
                        twisted_tables::rescanNow();
                        break;
                    }
                }
                resolveRefs();
                work = Work::kBeginProject;
            }
            else if (++waited > kWaitSteps)
                fail("The card's lists can't be read", "The new files stay. Try again");
            break;
        case Work::kEndProject:
        {
            host.tellPath(part, target);
            int open = found.notes;
            for (int i = 0; i < refs; i++)
            {
                open += !ref[i].here || (newPlace[i] < 0 && ref[i].kind == Kind::kTable);
                if (!ref[i].here && ref[i].kind != Kind::kTable)
                    newPlace[i] = project_engines::emptyPlace(ref[i].kind, ref[i].part); // it never plays another sound instead
            }
            if (!rewritePatches(part) || !writeRecord(part) || !writeFrozen(part))
                return;
            if (!FileRecovery::takePlace(fs, part, target))
                return fail("Can't write on the card");
            part[0] = '\0';
            FileRecovery::end(fs);
            snprintf(first, sizeof(first), "Restored: %.50s", target);
            if (open > 0)
            {
                snprintf(second, sizeof(second), "%d of its sounds are not here: use Check Project", open);
            }
            else
                snprintf(second, sizeof(second), "Complete");
            finish();
            break;
        }
        default: break;
    }
}

// Where each of the project's needs is on this card now
void ProjectJob::resolveRefs()
{
    for (int i = 0; i < refs; i++)
    {
        const Ref& r = ref[i];
        newPlace[i] = -1;
        if (r.kind == Kind::kTable)
        {
            if (!r.here)
            {
                // The file was missing already. Its number may be another file's here: it gets one of its own, for its name
                if (work == Work::kSettle && r.path[0] != '\0')
                {
                    const int id = twisted_tables::reserve(r.path);
                    newPlace[i] = id > 0 ? id : -1;
                }
                continue;
            }
            int id = 0;
            if (r.whole == 0 && assetFile(i, other, sizeof(other)))
                ref[i].whole = project_sounds::wholeMark(fs, other, io); // every byte has to be the same
            if (r.bytes != 0 && project_sounds::findTable(fs, r, true, io, id) == project_sounds::Table::kFound)
                newPlace[i] = id;
            continue;
        }
        if (!r.here)
            continue;
        const uint32_t n = project_engines::contentBytes(r.kind);
        if (!assetFile(i, other, sizeof(other)))
            continue;
        auto [isOpen, file] = fs->openFile(other, FileSystem::kRead);
        if (!isOpen)
            continue;
        if (fs->readFile(io, n, file) == static_cast<int32_t>(n))
            newPlace[i] = project_engines::findContent(r.kind, io, r.value);
        fs->closeFile(file);
    }
}

// A wavetable file that is not here yet, to its own path; if another file is there, beside it with a number
void ProjectJob::installRef()
{
    const int i = at++;
    const Ref& r = ref[i];
    if (r.kind != Kind::kTable || !r.here || newPlace[i] >= 0)
        return;
    for (int k = 0; k < i; k++)
        if (installed[k] && ref[k].bytes == r.bytes && ref[k].mark == r.mark && strcmp(ref[k].path, r.path) == 0)
        {
            return; // the same for another part
        }
    char from[kMaxFilePathLen + 1], making[kMaxFilePathLen + 1];
    if (!assetFile(i, from, sizeof(from)))
        return fail("A path is too long", r.name);
    // Not into the main folder: its files are user banks as well, whose places would move
    const bool inMain = strchr(r.path, '/') == nullptr;
    snprintf(other, sizeof(other), "%s/%s%s", kTables, inMain ? "Restored/" : "", r.path);
    if (inMain || fs->exists(other))
    {
        char dir[kMaxFilePathLen + 1];
        polystrncpy(dir, other, sizeof(dir));
        *strrchr(dir, '/') = '\0';
        if (fs->exists(other) && !FileOpsWorker::makeAutoRenamePath(fs, dir, nameOf(r.path), false, other, sizeof(other)))
            return fail("No free name for a wavetable", r.name);
        // from now on it is known by that name (resolveRefs)
        const size_t skip = strlen(kTables) + 1;
        if (strlen(other) - skip >= sizeof(r.path))
            return fail("A path is too long", r.name);
        for (int k = refs - 1; k >= i; k--)
            if (k == i || (ref[k].here && ref[k].kind == Kind::kTable && ref[k].mark == r.mark && ref[k].bytes == r.bytes && strcmp(ref[k].path, r.path) == 0))
            {
                snprintf(ref[k].path, sizeof(ref[k].path), "%s", other + skip);
                installed[k] = true;
            }
    }
    installed[i] = true;
    if (!makeFolders(other) || !FileRecovery::besideTarget(other, FileRecovery::kPartName, making) || !FileRecovery::begin(fs, FileRecovery::Step::kCopy, other))
        return fail("Can't write on the card");
    path[0] = '>';
    polystrncpy(path + 1, other, sizeof(path) - 1);
    copy(from, making, false, 0);
}

// TG-177: the restored project knows its sounds by their content. What this card doesn't have plays from the project
bool ProjectJob::writeRecord(const char* dir)
{
    using project_sounds::Entry;
    static_assert(kIoBytes >= project_sounds::kMost * sizeof(Entry) + 8 * 1024 && project_engines::kMostContent <= 4096);
    Entry* const now = reinterpret_cast<Entry*>(io + 8 * 1024);
    int n = 0;
    while (n < std::min(refs, project_sounds::kMost) && ref[n].part < kFrozenPart) // the frozen ones are behind them, with records of their own
        n++;
    for (int i = 0; i < n; i++)
    {
        const Ref& r = ref[i];
        Entry& e = *new (&now[i]) Entry();
        e.ref = r;
        e.ref.value = newPlace[i] >= 0 ? newPlace[i] : r.value;
        e.type = engineType[r.part];
        e.isSet = rawSet[i];
        e.raw = rawValue[i];
        e.standIn = r.kind == Kind::kTable ? !r.here && r.bytes != 0 : e.isSet && lround(e.raw) != lround(project_engines::paramValue(r, e.ref.value));
        if (r.kind == Kind::kTable && r.here && r.whole == 0)
        {
            snprintf(other, sizeof(other), "%s/%s", kTables, r.path);
            e.ref.whole = project_sounds::wholeMark(fs, other, io);
        }
    }
    if (!FileOpsWorker::joinPath(dir, project_sounds::kFileName, path, sizeof(path)))
        return fail("A path is too long"), false;
    // A damaged one stays as it is until the player decides (Relink Missing): these places may be wrong
    if (char whole[kMaxFilePathLen + 1]; !recordAnew && project_sounds::best(fs, path, whole, sizeof(whole)) == project_sounds::Health::kDamaged)
        return true;
    if (n == 0)
        return project_sounds::clear(fs, path) || (fail("Can't write on the card"), false);
    struct Assets : project_sounds::Source
    {
        ProjectJob* job;
        bool content(int i, uint8_t* to) override
        {
            if (job->op != Op::kRestore)
                return job->soundOf(i); // into io, which is `to`
            char file[kMaxFilePathLen + 1];
            const int32_t bytes = static_cast<int32_t>(project_engines::contentBytes(job->ref[i].kind));
            if (!job->assetFile(i, file, sizeof(file)))
                return false;
            auto [isOpen, h] = job->fs->openFile(file, FileSystem::kRead);
            const bool ok = isOpen && job->fs->readFile(to, bytes, h) == bytes;
            if (isOpen)
                job->fs->closeFile(h);
            return ok;
        }
    } assets;
    assets.job = this;
    assets.buffer = io;
    if (!makeFolders(path) || !project_sounds::save(fs, path, now, n, assets))
        return fail("Can't write on the card"), false;
    return true;
}

// TG-119: the records of the frozen sounds follow the wavetables that have another name or file by now
bool ProjectJob::writeFrozen(const char* dir)
{
    using project_sounds::Entry;
    Entry* const now = reinterpret_cast<Entry*>(io + 8 * 1024);
    for (int slot = 0; slot < kFrozenSlots; slot++)
    {
        char file[32];
        snprintf(file, sizeof(file), "patterns/frozen_%d.sounds", slot + 1);
        if (!FileOpsWorker::joinPath(dir, file, path, sizeof(path)) || project_sounds::best(fs, path, other, sizeof(other)) != project_sounds::Health::kGood)
            continue; // none. A damaged one was told and stays as it is
        const int n = project_sounds::load(fs, other, now, project_sounds::kMost);
        bool any = false;
        for (int i = 0; i < n; i++)
        {
            Ref& e = now[i].ref;
            for (int k = 0; e.kind == Kind::kTable && e.path[0] != '\0' && k < refs; k++)
            {
                const Ref& r = ref[k];
                const bool same = e.bytes != 0 && r.bytes == e.bytes && r.mark == e.mark, chosen = op == Op::kRelink && newPlace[k] >= 0 && strcmp(r.name, e.name) == 0;
                if (r.kind != Kind::kTable || !r.here || (!same && !chosen))
                    continue;
                if (strcmp(r.path, e.path) != 0 || !same)
                {
                    any = true;
                    snprintf(e.path, sizeof(e.path), "%s", r.path);
                    e.here = true;
                    e.bytes = r.bytes;
                    e.mark = r.mark;
                    e.whole = same ? e.whole : 0;
                }
                break;
            }
        }
        if (!any)
            continue;
        struct Same : project_sounds::Source
        {
            FileSystem* fs;
            const char* file;
            const Entry* entries;
            bool content(int i, uint8_t* to) override { return project_sounds::content(fs, file, entries[i], to); }
        } source;
        source.buffer = io;
        source.fs = fs;
        source.file = other;
        source.entries = now;
        if (!project_sounds::save(fs, path, now, n, source))
            return fail("Can't write on the card"), false;
    }
    return true;
}

// A project gets the numbers of this card. After a power cut there is the old file or the new one
bool ProjectJob::rewritePatches(const char* dir)
{
    for (int part3 = 0; part3 < 3; part3++)
    {
        bool any = false, mine = false;
        for (int i = 0; i < refs; i++)
        {
            mine |= ref[i].part == part3;
        }
        if (!mine)
            continue;
        snprintf(path, sizeof(path), "%.240s/%d.patch", dir, part3);
        int type, count;
        if (!readPatch(path, part3, type, count))
            return fail("A synth patch is damaged"), false;
        engineType[part3] = type;
        const size_t bytes = fs->getFileSize(path);
        for (int i = 0; i < refs; i++)
        {
            const Ref& r = ref[i];
            if (r.part != part3)
                continue;
            rawSet[i] = r.param < count && set[r.param];
            rawValue[i] = rawSet[i] ? value[r.param] : 0.0f;
            if (newPlace[i] < 0 || (newPlace[i] == r.value && (!rawSet[i] || lround(rawValue[i]) == lround(project_engines::paramValue(r, newPlace[i])))))
                continue;
            any = true;
            if (place[r.param] == 0)
            {
                newPlace[i] = -1; // told at the end
                continue;
            }
            const float v = project_engines::paramValue(r, newPlace[i]);
            memcpy(io + place[r.param], &v, 4);
            rawSet[i] = true;
            rawValue[i] = v;
        }
        if (any && !FileRecovery::replaceFile(fs, path, io, bytes))
            return fail("Can't write on the card"), false;
    }
    return true;
}
#endif
