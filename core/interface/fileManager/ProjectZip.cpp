// Twisted (TG-176): an archive as one ZIP file, and a project or an archive out of any ZIP file. Part of ProjectJob.
//
// Made here: nothing is compressed (samples hardly shrink), each file begins at a sector's edge, the archive's own list is the
// first. The index at the end needs no memory: it is worked out again from that list. Then the whole ZIP is read once more.
// Read: files that are stored or deflated, as every computer writes them. Names that lead out of the folder are refused,
// __MACOSX and .DS_Store are left out. Not ZIP64 (4 GB and more), not encrypted.
#include "ProjectJob.h"

#if TW_PROJECT_JOB
#include "FileRecovery.h"
#include "ProjectJobText.h"
#include "util_string.h"

#include <algorithm>
#include <cstdlib>

using namespace project_job_text;

namespace
{
constexpr uint32_t kLocal = 0x04034b50, kIndex = 0x02014b50, kEnd = 0x06054b50;
constexpr uint32_t kLocalBytes = 30, kIndexBytes = 46, kEndBytes = 22, kSector = 512;
constexpr uint16_t kDate = 0x0021; // the Tracker has no clock: 1 January 1980
constexpr int kFinished = 3, kStoredBlock = 1, kSymbols = 2;
constexpr uint32_t kWindow = ProjectJob::kIoBytes; // deflate looks back 32 KB at most
static_assert(kWindow == 32768);

void to16(uint8_t* p, uint32_t v)
{
    p[0] = static_cast<uint8_t>(v);
    p[1] = static_cast<uint8_t>(v >> 8);
}
void to32(uint8_t* p, uint32_t v)
{
    to16(p, v);
    to16(p + 2, v >> 16);
}
// The header's filler, so that the data begins at a sector's edge: at least its own four bytes
uint32_t fillerOf(uint32_t at, uint32_t name) { return 4 + (kSector - (at + kLocalBytes + name + 4) % kSector) % kSector; }
bool endsWith(const char* text, const char* end)
{
    const size_t n = strlen(text), k = strlen(end);
    return n >= k && strcasecmp(text + n - k, end) == 0;
}
} // namespace

bool ProjectJob::isZip(const char* path) { return strlen(path) > 4 && endsWith(path, ".zip"); }

void ProjectJob::startZip()
{
    if (op == Op::kZip)
    {
        if (!isArchive(fs, project))
            return fail("This is not an archive", nameOf(project));
        work = Work::kZipList;
    }
    else
    {
        if (!isZip(project) || !fs->exists(project))
            return fail("This is not a ZIP file", nameOf(project));
        work = Work::kUnzipOpen;
    }
}

bool ProjectJob::put(const void* data, uint32_t n)
{
    if (fs->writeFile(data, n, writing) != static_cast<int32_t>(n))
    {
        fail("Write error (SD full?)");
        return false;
    }
    z.written += n;
    return true;
}

//====================================================================================================== an archive into a ZIP
void ProjectJob::zipHeader(uint32_t crc, uint32_t bytes, const char* below)
{
    uint8_t h[kLocalBytes + 2 * (kMaxFilePathLen + 1) + 4]{};
    char name[2 * (kMaxFilePathLen + 1)];
    const uint32_t n = static_cast<uint32_t>(snprintf(name, sizeof(name), "%s/%s", nameOf(project), below));
    to32(h, kLocal);
    to16(h + 4, 10);
    to16(h + 12, kDate);
    to32(h + 14, crc);
    to32(h + 18, bytes);
    to32(h + 22, bytes);
    to16(h + 26, n);
    const uint32_t filler = fillerOf(z.written, n);
    to16(h + 28, filler);
    memcpy(h + kLocalBytes, name, n);
    to16(h + kLocalBytes + n, 0xD935); // Android's name for it: readers skip what they don't know
    to16(h + kLocalBytes + n + 2, filler - 4);
    static constexpr uint8_t kNothing[kSector] = {};
    if (!put(h, kLocalBytes + n + 4) || !put(kNothing, filler - 4))
        return;
    char from[kMaxFilePathLen + 1];
    if (!FileOpsWorker::joinPath(project, below, from, sizeof(from)))
        return fail("A path is too long", below);
    auto [isOpen, file] = fs->openFile(from, FileSystem::kRead);
    if (!isOpen)
        return fail("A file is missing", nameOf(from));
    reading = file;
    fileSize = bytes;
    fileDone = fileCrc = 0;
    wantCrc = crc;
    polystrncpy(copyTo, from, sizeof(copyTo));
    if (fs->getFileSize(reading) != bytes)
        return fail("A file is damaged", nameOf(from));
    work = Work::kZipData;
}

void ProjectJob::stepZip()
{
    const auto openList = [this]
    {
        FileOpsWorker::joinPath(project, kManifest, path, sizeof(path));
        auto [isOpen, file] = fs->openFile(path, FileSystem::kRead);
        manifest = isOpen ? file : nullptr;
        manifestCrc = bufferAt = bufferFill = 0;
        if (!isOpen)
            fail("Can't read the archive");
        return isOpen;
    };
    const uint32_t top = static_cast<uint32_t>(strlen(nameOf(project))) + 1;
    switch (work)
    {
        case Work::kZipList: // its list as a file
        {
            if (reading == nullptr)
            {
                FileOpsWorker::joinPath(project, kManifest, path, sizeof(path));
                auto [isOpen, file] = fs->openFile(path, FileSystem::kRead);
                if (!isOpen)
                    return fail("Can't read the archive");
                reading = file;
                z.listBytes = z.listCrc = 0;
            }
            const int32_t n = fs->readFile(io, kIoBytes, reading);
            if (n < 0)
                return fail("Read error", kManifest);
            z.listCrc = crcOf(z.listCrc, io, static_cast<uint32_t>(n));
            z.listBytes += static_cast<uint32_t>(n);
            if (n == static_cast<int32_t>(kIoBytes))
                break;
            fs->closeFile(reading);
            reading = nullptr;
            total = z.listBytes;
            needed = kEndBytes + kIndexBytes + kLocalBytes + 2 * (top + strlen(kManifest)) + kSector; // what is not a file's data
            fileCount = 1;
            if (openList())
                work = Work::kZipMeasure;
            break;
        }
        case Work::kZipMeasure:
            for (int i = 0; i < 64; i++)
            {
                if (!nextLine())
                    return;
                char* f = text;
                const char* const what = field(f);
                if (strcmp(what, "file") == 0)
                {
                    (void)field(f);
                    total += strtoul(field(f), nullptr, 10);
                    needed += kIndexBytes + kLocalBytes + 2 * (top + strlen(field(f))) + kSector;
                    fileCount++;
                }
                if (strcmp(what, "end") != 0)
                    continue;
                if (strtoul(field(f), nullptr, 16) != manifestCrc || atoi(field(f)) != fileCount - 1)
                    return fail("The archive's list is damaged");
                closeAll();
                uint64_t free = 0;
                if (total + needed > 0xFFFFFFF0u || fileCount > 65000)
                    return fail("Too big for a ZIP file", "Copy the archive's folder instead");
                if (fs->getFreeSpace(free, cluster) && total + needed + 2ull * cluster > free)
                    return fail("Not enough space on the card");
                char mb[16];
                size(total + needed, mb, sizeof(mb));
                snprintf(first, sizeof(first), "Make a ZIP file of %d files, %s?", fileCount, mb);
                snprintf(second, sizeof(second), "The archive's folder stays");
                total *= 2; // read again
                work = Work::kZipBegin;
                state = State::kAsk;
                return;
            }
            break;

        case Work::kZipBegin:
        {
            snprintf(titleText, sizeof(titleText), "Packing %.30s...", nameOf(project));
            int number = 0;
            do
                number == 0 ? snprintf(target, sizeof(target), "%.240s.zip", project) : snprintf(target, sizeof(target), "%.240s_%d.zip", project, number);
            while (fs->exists(target) && ++number <= 999);
            char making[kMaxFilePathLen + 1];
            if (number > 999)
                return fail("No number left: delete old ZIP files");
            if (!FileRecovery::besideTarget(target, FileRecovery::kPartName, making) || !FileRecovery::begin(fs, FileRecovery::Step::kCopy, target))
                return fail("Can't write on the card");
            polystrncpy(part, making, sizeof(part));
            auto [isOpen, file] = fs->openFile(part, FileSystem::kWriteCreateNew);
            if (!isOpen)
                return fail("Can't write on the card");
            writing = file;
            z.written = 0;
            fileCount = 0;
            if (openList())
                zipHeader(z.listCrc, z.listBytes, kManifest);
            break;
        }
        case Work::kZipFiles:
        {
            if (!nextLine())
                return;
            char* f = text;
            const char* const what = field(f);
            if (strcmp(what, "end") == 0)
            {
                fs->closeFile(manifest);
                manifest = nullptr;
                z.indexAt = z.written;
                phase = 0;
                z.before = 0; // where the next file is
                z.entries = 0;
                if (openList())
                    work = Work::kZipIndex;
                break;
            }
            if (strcmp(what, "file") != 0)
                break;
            const uint32_t crc = strtoul(field(f), nullptr, 16), bytes = strtoul(field(f), nullptr, 10);
            const char* const below = field(f);
            if (below[0] == '\0' || strstr(below, "..") != nullptr)
                return fail("The archive's list is damaged");
            zipHeader(crc, bytes, below);
            break;
        }
        case Work::kZipData:
        {
            const uint32_t n = std::min(kIoBytes, fileSize - fileDone);
            if (n > 0 && fs->readFile(io, n, reading) != static_cast<int32_t>(n))
                return fail("Read error", nameOf(copyTo));
            if (n > 0 && !put(io, n))
                return;
            fileCrc = crcOf(fileCrc, io, n);
            fileDone += n;
            moved += n;
            if (fileDone < fileSize)
                break;
            fs->closeFile(reading);
            reading = nullptr;
            if (fileCrc != wantCrc)
                return fail("A file is damaged", nameOf(copyTo));
            work = Work::kZipFiles;
            break;
        }
        case Work::kZipIndex: // the list again, each file with its place
            for (int i = 0; i < 32; i++)
            {
                const char* below = kManifest;
                uint32_t crc = z.listCrc, bytes = z.listBytes;
                if (phase != 0)
                {
                    if (!nextLine())
                        return;
                    char* f = text;
                    const char* const what = field(f);
                    if (strcmp(what, "end") == 0)
                    {
                        uint8_t e[kEndBytes]{};
                        to32(e, kEnd);
                        to16(e + 8, z.entries);
                        to16(e + 10, z.entries);
                        to32(e + 12, z.written - z.indexAt);
                        to32(e + 16, z.indexAt);
                        if (!put(e, sizeof(e)))
                            return;
                        closeAll();
                        z.whole = true;
                        snprintf(titleText, sizeof(titleText), "Checking the ZIP...");
                        work = Work::kUnzipOpen;
                        return;
                    }
                    if (strcmp(what, "file") != 0)
                        continue;
                    crc = strtoul(field(f), nullptr, 16);
                    bytes = strtoul(field(f), nullptr, 10);
                    below = field(f);
                }
                phase = 1;
                uint8_t h[kIndexBytes]{};
                const uint32_t n = top + static_cast<uint32_t>(strlen(below));
                to32(h, kIndex);
                to16(h + 4, 20);
                to16(h + 6, 10);
                to16(h + 14, kDate);
                to32(h + 16, crc);
                to32(h + 20, bytes);
                to32(h + 24, bytes);
                to16(h + 28, n);
                to32(h + 42, z.before);
                if (!put(h, sizeof(h)) || !put(nameOf(project), top - 1) || !put("/", 1) || !put(below, n - top))
                    return;
                z.before += kLocalBytes + n + fillerOf(z.before, n) + bytes;
                z.entries++;
            }
            break;
        default: break;
    }
}

//====================================================================================================== out of a ZIP
bool ProjectJob::rewindIndex()
{
    bufferAt = bufferFill = 0;
    fileCount = 0;
    at = 0;
    if (fs->seekFile(z.indexAt, manifest))
        return true;
    fail("Read error", nameOf(project));
    return false;
}

bool ProjectJob::nextZipEntry(ZipEntry& e)
{
    const auto take = [this](uint8_t* to, uint32_t n) // to: nullptr: skip them
    {
        while (n > 0)
        {
            if (bufferAt >= bufferFill)
            {
                const int32_t got = fs->readFile(buffer, sizeof(buffer), manifest);
                if (got <= 0)
                    return false;
                bufferAt = 0;
                bufferFill = static_cast<uint32_t>(got);
            }
            const uint32_t k = std::min(n, bufferFill - bufferAt);
            if (to != nullptr)
            {
                memcpy(to, buffer + bufferAt, k);
                to += k;
            }
            bufferAt += k;
            n -= k;
        }
        return true;
    };
    const auto no = [this](const char* why, const char* what)
    {
        fail(why, what);
        return false;
    };
    uint8_t h[kIndexBytes];
    if (!take(h, sizeof(h)) || u32(h) != kIndex)
        return no("The ZIP file is damaged", "Its index");
    const uint32_t n = u16(h + 28), rest = u16(h + 30) + u16(h + 32);
    if (n > kMaxFilePathLen)
        return no("A path in the ZIP is too long", "");
    if (!take(reinterpret_cast<uint8_t*>(e.name), n) || !take(nullptr, rest))
        return no("The ZIP file is damaged", "Its index");
    e.name[n] = '\0';
    e.nameCrc = crcOf(0, e.name, n);
    e.method = u16(h + 10);
    e.crc = u32(h + 16);
    e.packed = u32(h + 20);
    e.bytes = u32(h + 24);
    e.at = u32(h + 42);
    at++;
    // names: one way to write them
    char* to = e.name;
    for (const char* from = e.name; *from != '\0'; from++)
    {
        const uint8_t c = static_cast<uint8_t>(*from);
        if (c >= 0x80 && c < 0xC0 && (u16(h + 8) & 0x800) != 0)
            continue; // the rest of a letter that the Tracker has no name for
        *to++ = c >= 0xC0 && (u16(h + 8) & 0x800) != 0 ? '_' : c == '\\' ? '/' : static_cast<char>(c);
    }
    *to = '\0';
    if (strlen(e.name) < n && (u16(h + 8) & 0x800) == 0)
        return no("The ZIP file is damaged", "A name");
    const char* const name = nameOf(e.name);
    if (strncmp(e.name, "__MACOSX/", 9) == 0 || name[0] == '.' || strcasecmp(name, "Thumbs.db") == 0)
        e.name[0] = '\0'; // a computer's own notes
    if (e.name[0] == '/' || strstr(e.name, "../") != nullptr || strcmp(name, "..") == 0 || strstr(e.name, "//") != nullptr || strpbrk(e.name, ":*?\"<>|") != nullptr)
        return no("The ZIP has a name that can't be used", e.name);
    for (const char* c = e.name; *c != '\0'; c++)
        if (static_cast<uint8_t>(*c) < 32)
            return no("The ZIP has a name that can't be used", "");
    if (e.name[0] == '\0' || name[0] == '\0') // nothing, or a folder: it is made with its first file
    {
        e.method = 0xFFFF;
        return true;
    }
    if ((u16(h + 8) & 1) != 0)
        return no("The ZIP file has a password", "Pack it again without one");
    if (e.packed == 0xFFFFFFFFu || e.bytes == 0xFFFFFFFFu || e.at == 0xFFFFFFFFu)
        return no("The ZIP file is too big", "4 GB at most");
    if (e.method != 0 && e.method != 8)
        return no("Packed in a way the Tracker can't read", name);
    if (e.method == 0 && e.packed != e.bytes)
        return no("The ZIP file is damaged", name);
    return true;
}

void ProjectJob::stepUnzip()
{
    const char* const zip = z.whole ? part : project;
    const bool tests = op != Op::kUnzip;
    switch (work)
    {
        case Work::kUnzipOpen:
        {
            auto [isOpen, file] = fs->openFile(zip, FileSystem::kRead);
            if (!isOpen)
                return fail("Can't read the ZIP file", nameOf(zip));
            manifest = file;
            auto [isToo, data] = fs->openFile(zip, FileSystem::kRead);
            if (!isToo)
                return fail("Can't read the ZIP file", nameOf(zip));
            reading = data;
            // the last thing in it, before at most a comment
            const uint64_t bytes = fs->getFileSize(manifest);
            const uint32_t n = static_cast<uint32_t>(std::min<uint64_t>(bytes, kIoBytes));
            if (bytes > 0xFFFFFFFFu)
                return fail("The ZIP file is too big", "4 GB at most");
            if (n < kEndBytes || !fs->seekFile(static_cast<uint32_t>(bytes) - n, manifest) || fs->readFile(io, n, manifest) != static_cast<int32_t>(n))
                return fail("This is not a whole ZIP file", nameOf(zip));
            int32_t k = static_cast<int32_t>(n - kEndBytes);
            while (k >= 0 && !(u32(io + k) == kEnd && k + kEndBytes + u16(io + k + 20) == n))
                k--;
            if (k < 0)
                return fail("This is not a whole ZIP file", "Its end is missing");
            const uint8_t* const e = io + k;
            z.entries = u16(e + 10);
            z.indexSize = u32(e + 12);
            z.indexAt = u32(e + 16);
            if (z.entries == 0xFFFF || z.indexAt == 0xFFFFFFFFu)
                return fail("The ZIP file is too big", "4 GB at most");
            if (u16(e + 8) != z.entries || static_cast<uint64_t>(z.indexAt) + z.indexSize > bytes || z.entries == 0)
                return fail("The ZIP file is damaged", "Its index");
            z.top = -1;
            phase = 0;
            if (!z.whole)
                total = 0;
            needed = 0;
            if (rewindIndex())
                work = Work::kUnzipLook;
            break;
        }
        case Work::kUnzipLook:
        {
            // phase, a bit each: an archive's list and a project's file, in the first folder (1, 2) or outside of any (4, 8)
            for (int i = 0; i < 32 && at < z.entries; i++)
            {
                ZipEntry& e = z.entry;
                if (!nextZipEntry(e))
                    return;
                if (e.method == 0xFFFF)
                    continue;
                const char* const slash = strchr(e.name, '/');
                const int folder = slash != nullptr ? static_cast<int>(slash - e.name) + 1 : 0;
                if (z.top < 0)
                {
                    z.top = folder;
                    polystrncpy(other, e.name, sizeof(other)); // the folder
                }
                if (folder != z.top || strncmp(e.name, other, static_cast<size_t>(folder)) != 0)
                    z.top = 0; // not all in one folder
                const int bit = folder > 0 ? 0 : 2;
                if (strcasecmp(e.name + folder, kManifest) == 0)
                    phase |= 1 << bit;
                if (strcasecmp(e.name + folder, "project.mt") == 0)
                    phase |= 2 << bit;
                if (!z.whole)
                    total += e.bytes;
                needed += onCard(e.bytes) + cluster;
                fileCount++;
            }
            if (at < z.entries)
                return;
            if (z.top <= 0)
                phase >>= 2;
            const bool isProject = (phase & 2) != 0;
            phase = isProject && (phase & 1) != 0 ? 1 : 0; // an archive
            if (z.top < 0)
                return fail("The ZIP file is empty", nameOf(project));
            if (tests)
            {
                candidate = isProject ? 1 + phase : 0;
                if (rewindIndex())
                    work = Work::kUnzipFiles;
                return;
            }
            if (!isProject)
                return fail("There is no project in this ZIP", "project.mt must be at its top, or in one folder");
            char name[FileOpsWorker::kMaxProjectNameLen + 1];
            if (z.top > 0)
                snprintf(target, sizeof(target), "%.*s", z.top - 1, other);
            else
            {
                polystrncpy(target, nameOf(project), sizeof(target));
                target[strlen(target) - 4] = '\0';
            }
            polystrncpy(name, target, sizeof(name));
            polystrncpy(target, name, sizeof(target));
            uint64_t free = 0;
            if (fs->getFreeSpace(free, cluster) && needed + 512 * 1024 > free)
                return fail("Not enough space on the card");
            char mb[16];
            size(total, mb, sizeof(mb));
            snprintf(first, sizeof(first), "Unpack %.32s? %d files, %s", name, fileCount, mb);
            snprintf(second, sizeof(second), phase != 0 ? "An archive: Restore Project comes after this" : "A project: it goes to Projects");
            total *= 2; // read again
            work = Work::kUnzipBegin;
            state = State::kAsk;
            break;
        }
        case Work::kUnzipBegin:
        {
            const char* const folder = phase != 0 ? kArchiveFolder : kProjectFolder;
            char making[kMaxFilePathLen + 1];
            if (!fs->exists(folder))
                fs->mkdir(0, folder);
            if (!FileOpsWorker::numberedPath(fs, folder, target, other, sizeof(other)))
                return fail("No number left: delete old ones");
            polystrncpy(target, other, sizeof(target));
            if (!FileRecovery::besideTarget(target, FileRecovery::kPartName, making) || !FileRecovery::begin(fs, FileRecovery::Step::kCopy, target))
                return fail("Can't write on the card");
            polystrncpy(part, making, sizeof(part));
            if (!fs->mkdir(0, part))
                return fail("Can't write on the card");
            snprintf(titleText, sizeof(titleText), "Unpacking %.28s...", nameOf(target));
            if (rewindIndex())
                work = Work::kUnzipFiles;
            break;
        }
        case Work::kUnzipFiles:
        {
            if (at >= z.entries)
            {
                work = Work::kUnzipEnd;
                break;
            }
            ZipEntry& e = z.entry;
            if (!nextZipEntry(e))
                return;
            if (e.method == 0xFFFF)
                break;
            fileCount++;
            uint8_t h[kLocalBytes];
            if (reading == nullptr) // the file before was read again through it
            {
                auto [isOpen, file] = fs->openFile(zip, FileSystem::kRead);
                if (!isOpen)
                    return fail("Can't read the ZIP file", nameOf(zip));
                reading = file;
            }
            if (!fs->seekFile(e.at, reading) || fs->readFile(h, sizeof(h), reading) != static_cast<int32_t>(sizeof(h)) || u32(h) != kLocal || u16(h + 8) != e.method ||
                u16(h + 26) > sizeof(path) || fs->readFile(path, u16(h + 26), reading) != u16(h + 26) || crcOf(0, path, u16(h + 26)) != e.nameCrc ||
                !fs->seekFile(e.at + kLocalBytes + u16(h + 26) + u16(h + 28), reading))
                return fail("The ZIP file is damaged", nameOf(e.name));
            if (!tests)
            {
                if (!FileOpsWorker::joinPath(part, e.name + z.top, copyTo, sizeof(copyTo)))
                    return fail("A path is too long", nameOf(e.name));
                if (!makeFolders(copyTo))
                    return fail("Can't write on the card");
                auto [isOpen, file] = fs->openFile(copyTo, FileSystem::kWriteCreateNew);
                if (!isOpen)
                    return fail("Can't write on the card", nameOf(e.name));
                writing = file;
            }
            z.packedLeft = e.packed;
            z.mode = 0;
            z.last = false;
            z.bits = z.windowAt = z.inAt = z.inFill = 0;
            z.bitCount = 0;
            fileDone = fileCrc = 0;
            work = Work::kUnzipData;
            break;
        }
        case Work::kUnzipData:
        {
            const ZipEntry& e = z.entry;
            const uint8_t* data = io;
            int n;
            if (e.method == 0)
            {
                n = static_cast<int>(std::min(kIoBytes, e.bytes - fileDone));
                if (n > 0 && fs->readFile(io, n, reading) != n)
                    return fail("The ZIP file is damaged", nameOf(e.name));
            }
            else
            {
                const uint32_t from = z.windowAt < kWindow ? z.windowAt : 0;
                n = inflate();
                data = io + from;
                if (n < 0 || static_cast<uint32_t>(n) > e.bytes - fileDone)
                    return fail("The ZIP file is damaged", nameOf(e.name));
            }
            if (!tests && n > 0 && fs->writeFile(data, n, writing) != n)
                return fail("Write error (SD full?)");
            fileCrc = crcOf(fileCrc, data, static_cast<uint32_t>(n));
            fileDone += static_cast<uint32_t>(n);
            moved += static_cast<uint32_t>(n);
            if (e.method == 0 ? fileDone < e.bytes : z.mode != kFinished)
                break;
            if (fileDone != e.bytes || fileCrc != e.crc)
                return fail("The ZIP file is damaged", nameOf(e.name));
            work = Work::kUnzipFiles;
            if (tests)
                break;
            fs->closeFile(writing);
            writing = nullptr;
            fs->closeFile(reading);
            reading = nullptr;
            check(copyTo, e.crc);
            break;
        }
        case Work::kUnzipEnd:
        {
            closeAll();
            if (op == Op::kTestZip)
            {
                snprintf(first, sizeof(first), "The ZIP file is whole: %d files", fileCount);
                snprintf(second, sizeof(second), candidate == 2 ? "An archive is in it" : candidate == 1 ? "A project is in it" : "But no project");
                return finish();
            }
            if (!tests && phase == 0)
                host.tellPath(part, target);
            if (!FileRecovery::takePlace(fs, part, target))
                return fail("Can't write on the card");
            part[0] = '\0';
            FileRecovery::end(fs);
            if (op == Op::kZip)
            {
                char mb[16];
                size(z.written, mb, sizeof(mb));
                snprintf(first, sizeof(first), "%.60s", nameOf(target));
                snprintf(second, sizeof(second), "%d files, %s, in Project Archives", fileCount, mb);
            }
            else
            {
                snprintf(first, sizeof(first), "Unpacked: %.60s", target);
                snprintf(second, sizeof(second), phase != 0 ? "Highlight it there, then Restore Project" : "%d files", fileCount);
            }
            finish();
            break;
        }
        default: break;
    }
}

//====================================================================================================== deflate (RFC 1951)
int ProjectJob::inBits(int n) // -1: the file ends too early
{
    while (z.bitCount < n)
    {
        if (z.inAt >= z.inFill)
        {
            const uint32_t k = std::min<uint32_t>(sizeof(z.in), z.packedLeft);
            if (k == 0 || fs->readFile(z.in, k, reading) != static_cast<int32_t>(k))
                return -1;
            z.packedLeft -= k;
            z.inAt = 0;
            z.inFill = k;
        }
        z.bits |= static_cast<uint32_t>(z.in[z.inAt++]) << z.bitCount;
        z.bitCount += 8;
    }
    const int v = static_cast<int>(z.bits & ((1u << n) - 1));
    z.bits >>= n;
    z.bitCount -= n;
    return v;
}

int ProjectJob::inSymbol(const uint16_t* count, const uint16_t* symbol) // one bit longer until it is a code
{
    int code = 0, firstCode = 0, index = 0;
    for (int length = 1; length <= 15; length++)
    {
        const int bit = inBits(1);
        if (bit < 0)
            return -1;
        code |= bit;
        if (code - count[length] < firstCode)
            return symbol[index + code - firstCode];
        index += count[length];
        firstCode = (firstCode + count[length]) << 1;
        code <<= 1;
    }
    return -1;
}

int ProjectJob::buildTable(uint16_t* count, uint16_t* symbol, const uint8_t* length, int n)
{
    memset(count, 0, 16 * sizeof(uint16_t));
    for (int i = 0; i < n; i++)
        count[length[i]]++;
    int left = 1;
    for (int k = 1; k <= 15; k++)
        if ((left = left * 2 - count[k]) < 0)
            return left;
    uint16_t offset[16];
    offset[1] = 0;
    for (int k = 1; k < 15; k++)
        offset[k + 1] = offset[k] + count[k];
    for (int i = 0; i < n; i++)
        if (length[i] != 0)
            symbol[offset[length[i]]++] = static_cast<uint16_t>(i);
    return count[0] == n ? 0 : left;
}

bool ProjectJob::inTables()
{
    static constexpr uint8_t kOrder[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    uint8_t length[288 + 30]{};
    const int nl = inBits(5) + 257, nd = inBits(5) + 1, nc = inBits(4) + 4;
    if (nl < 257 || nd < 1 || nc < 4 || nl > 286 || nd > 30)
        return false;
    for (int i = 0; i < nc; i++)
    {
        const int v = inBits(3);
        if (v < 0)
            return false;
        length[kOrder[i]] = static_cast<uint8_t>(v);
    }
    if (buildTable(z.lengthCount, z.lengthSymbol, length, 19) != 0)
        return false;
    memset(length, 0, 19);
    for (int i = 0; i < nl + nd;)
    {
        const int s = inSymbol(z.lengthCount, z.lengthSymbol);
        if (s < 0)
            return false;
        if (s < 16)
        {
            length[i++] = static_cast<uint8_t>(s);
            continue;
        }
        if (s == 16 && i == 0)
            return false;
        const uint8_t v = s == 16 ? length[i - 1] : 0;
        const int more = s == 16 ? inBits(2) : s == 17 ? inBits(3) : inBits(7);
        int times = more + (s == 18 ? 11 : 3);
        if (more < 0 || i + times > nl + nd)
            return false;
        while (times-- > 0)
            length[i++] = v;
    }
    if (length[256] == 0)
        return false;
    // a table may be incomplete only when it has a single code
    const int l = buildTable(z.lengthCount, z.lengthSymbol, length, nl);
    if (l < 0 || (l > 0 && nl != z.lengthCount[0] + z.lengthCount[1]))
        return false;
    const int d = buildTable(z.distanceCount, z.distanceSymbol, length + nl, nd);
    return d == 0 || (d > 0 && nd == z.distanceCount[0] + z.distanceCount[1]);
}

int ProjectJob::inflate()
{
    static constexpr uint16_t kLength[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
    static constexpr uint8_t kLengthBits[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
    static constexpr uint16_t kDistance[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
    static constexpr uint8_t kDistanceBits[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
    if (z.windowAt >= kWindow)
        z.windowAt = 0;
    const uint32_t from = z.windowAt;
    while (z.windowAt < kWindow)
    {
        if (z.mode == 0)
        {
            if (z.last)
            {
                z.mode = kFinished;
                break;
            }
            const int last = inBits(1), type = inBits(2);
            z.last = last == 1;
            z.left = 0;
            if (last < 0 || type < 0 || type == 3)
                return -1;
            if (type == 0)
            {
                z.bits = 0; // to the next byte
                z.bitCount = 0;
                const int n = inBits(16), check = inBits(16);
                if (n < 0 || check < 0 || (n ^ 0xFFFF) != check)
                    return -1;
                z.left = static_cast<uint32_t>(n);
                z.mode = n > 0 ? kStoredBlock : 0;
            }
            else if (type == 1)
            {
                uint8_t length[288];
                memset(length, 8, 144);
                memset(length + 144, 9, 112);
                memset(length + 256, 7, 24);
                memset(length + 280, 8, 8);
                (void)buildTable(z.lengthCount, z.lengthSymbol, length, 288);
                memset(length, 5, 30);
                (void)buildTable(z.distanceCount, z.distanceSymbol, length, 30);
                z.mode = kSymbols;
            }
            else if (!inTables())
                return -1;
            else
                z.mode = kSymbols;
        }
        else if (z.mode == kStoredBlock)
        {
            const int v = inBits(8);
            if (v < 0)
                return -1;
            io[z.windowAt++] = static_cast<uint8_t>(v);
            if (--z.left == 0)
                z.mode = 0;
        }
        else if (z.left > 0) // what is repeated, perhaps across the window's end
        {
            io[z.windowAt] = io[(z.windowAt - z.distance) & (kWindow - 1)];
            z.windowAt++;
            z.left--;
        }
        else
        {
            const int s = inSymbol(z.lengthCount, z.lengthSymbol);
            if (s < 0 || s > 285)
                return -1;
            if (s < 256)
                io[z.windowAt++] = static_cast<uint8_t>(s);
            else if (s == 256)
                z.mode = 0;
            else
            {
                const int more = inBits(kLengthBits[s - 257]), d = inSymbol(z.distanceCount, z.distanceSymbol);
                const int far = d < 0 || d > 29 ? -1 : inBits(kDistanceBits[d]);
                if (more < 0 || far < 0)
                    return -1;
                z.left = static_cast<uint32_t>(kLength[s - 257] + more);
                z.distance = static_cast<uint32_t>(kDistance[d] + far);
                if (z.distance > fileDone + z.windowAt - from)
                    return -1; // before the file's beginning
            }
        }
    }
    return static_cast<int>(z.windowAt - from);
}
#endif
