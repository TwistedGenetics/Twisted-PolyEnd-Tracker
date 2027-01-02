#!/usr/bin/env python3
"""Twisted (TG-119): a project counts as saved only when all its parts were copied. The real end of ProjectSave and its pattern step,
with stand-ins for the copies: each of them fails once."""
import os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
src = open(ROOT + "/core/FileManager/ProjectSave.cpp", newline="").read().replace("\r\n", "\n")
def body(name):
    i = src.index(name); return src[i:src.index("\n}\n", i) + 3]
STUB = r"""
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <string>
#define TW_BREAK_MEMORY 1
#define TW_MIXER_SCENES 1
#define TW_PATTERN_TOOLS 1
#define FILEMANAGER_HANDLE_SYNTH 1
constexpr int PATCH_SIZE = 256, PATTERN_INDEX_MAX = 255;
enum { fileTransferIdle, fileTransferInProgress, fileTransferEnd, fileTransferError, fileTransferFileNoExist, fmSaveEnd, fmSaveError, fmNoOperation };
static int call, failing, status, backups, kept; static bool damaged; static bool step() { return call++ != failing; }
struct FileSystem {}; struct Song { bool copyFile(const char*, const char*, bool* w) { *w = step(); return false; } bool copyPatternsMetadata(const char*, const char*, bool* w) { *w = step(); return false; } }; struct Synth { bool copyWorkspacePatches(const char*, const char*) { return step(); } };
struct Manager { Song s; Synth y; FileSystem f; const char* getCurrentProjectPath() { return "Projects"; } const char* getCurrentProjectName() { return "A"; } Song* getPatternsMetadata() { return &s; } Song* getTwistedSong() { return &s; } Synth* getSynth() { return &y; } FileSystem* getFileSystem() { return &f; } void setStatus(int s) { status = s; } void setCurrentOperation(int) {} } newFileManager;
struct BreakLabMemory { static bool copyFile(const char*, const char*) { return step(); } }; struct MoreSlices { static bool toProject(const char*, bool) { return false; } };
namespace mixer_scenes { bool copy(const char*, const char*) { return step(); } } namespace key_zone_store { bool copy(const char*, const char*) { return step(); } } namespace PatternStore { bool copySnapshots(const char*, const char*, bool keep) { kept = keep; return step(); } }
namespace project_sounds_service { void beforeSave() {} } namespace auto_backup_service { void saved() { backups++; } }
namespace project_sounds { enum class Health { kNone, kGood, kDamaged }; bool copy(FileSystem*, const char*, const char*, bool) { return step() && !damaged; } Health best(FileSystem*, const char*, char*, int) { return damaged ? Health::kDamaged : Health::kGood; } }
struct { struct { int projectNotSavedFlag; } values; } mtProject;
struct Transfer { int at = -1; int copyFile(const char* from, const char*) { const int n = atoi(from); return n % 50 ? fileTransferFileNoExist : n == at ? fileTransferError : fileTransferEnd; } } fileTransfer;
struct ProjectSave { bool isIncrementalSave = true; void clearExistingInstrumentList() {} void operationError() { status = fmSaveError; } void saveProjectFinish(); bool copyPaterns(int& idx); };
"""
names = sorted(set(re.findall(r"\bc(?:Projects|Workspace)\w+", body("void ProjectSave::saveProjectFinish") + body("bool ProjectSave::copyPaterns"))))
STUB += "".join('const char %s[] = "%s";\n' % (n, "%d" if n == "cWorkspacePatternFileFormat" else "%s/%s/%d" if "PatternFileFormat" in n else "%s/%s" if "Format" in n else "x") for n in names)
TEST = r"""
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
int main()
{
    int steps = 0;
    for (failing = -1; failing <= steps; failing++) { ProjectSave s; call = 0; backups = 0; status = 0; mtProject.values.projectNotSavedFlag = 1; s.saveProjectFinish(); if (failing < 0) steps = call; const bool fails = failing >= 0 && failing < steps; CHECK(status == (fails ? fmSaveError : fmSaveEnd) && mtProject.values.projectNotSavedFlag == fails && backups == !fails && call == steps && kept); } CHECK(steps == 9);
    damaged = true; failing = -1; { ProjectSave s; call = 0; s.saveProjectFinish(); CHECK(status == fmSaveEnd); } // told elsewhere, and no reason never to save again
    const auto patterns = [](int at) { fileTransfer.at = at; ProjectSave s; status = 0; int i = 1, n = 0; while (i <= PATTERN_INDEX_MAX && status == 0) { if (s.copyPaterns(i)) { i++; n++; } } return status == fmSaveError ? -1 : n; };
    CHECK(patterns(-1) == 6 && patterns(100) == -1 && patterns(250) == -1);
    printf("saving: all passed, %d copies, each failed once\n", steps);
}
"""
with tempfile.TemporaryDirectory() as d:
    open(d + "/t.cpp", "w").write(STUB + body("bool ProjectSave::copyPaterns") + body("void ProjectSave::saveProjectFinish") + TEST)
    subprocess.check_call(["g++", "-std=gnu++20", "-O1", "-w", "-fsanitize=address,undefined", d + "/t.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
