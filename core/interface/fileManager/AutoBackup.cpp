#include "AutoBackup.h"

#if TW_PROJECT_JOB
#include "FileRecovery.h"
#include "cr_section_macros.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

__NOINIT(EXTERNAL_RAM) char AutoBackup::said[2][80]; // written before it is shown

void AutoBackup::load(FileSystem* fs)
{
    settings = Settings();
    char text[96] = {};
    auto [isOpen, file] = fs->openFile(kSettings, FileSystem::kRead);
    if (!isOpen)
        return;
    const int32_t n = fs->readFile(text, sizeof(text) - 1, file);
    fs->closeFile(file);
    text[n > 0 ? n : 0] = '\0';
    if (const char* s = strstr(text, "After saving:"); s != nullptr)
        settings.onSave = strncmp(s + 13, " On", 3) == 0;
    if (const char* s = strstr(text, "Every:"); s != nullptr)
    {
        const int m = atoi(s + 6);
        settings.minutes = m == 5 || m == 10 || m == 15 || m == 30 ? m : 0;
    }
}

bool AutoBackup::store(FileSystem* fs, const Settings& s)
{
    if (isBusy())
        letGo();
    if (s.minutes != settings.minutes)
        waits = false;
    settings = s;
    wantSaved = wantSaved && s.onSave;
    char text[96];
    const int n = snprintf(text, sizeof(text), "After saving: %s\r\nEvery: %d minutes\r\n", s.onSave ? "On" : "Off", s.minutes);
    if (!fs->exists(ProjectJob::kBackupFolder) && !fs->mkdir(0, ProjectJob::kBackupFolder))
        return false;
    const bool ok = FileRecovery::replaceFile(fs, kSettings, text, n);
    FileRecovery::finish(fs);
    return ok;
}

void AutoBackup::opened(uint32_t ms)
{
    letGo();
    wantSaved = false;
    timerFrom = ms;
    waits = false;
    backedUp = seen;
}

void AutoBackup::letGo()
{
    if (job == nullptr)
        return;
    job->cancel(); // the files that have arrived stay
    job = nullptr;
    wantSaved |= !ofWorkspace; // again later
}

AutoBackup::Said AutoBackup::service(FileSystem* fs, const Now& now, void* memory, const ProjectJob::Host& host)
{
    if (!settings.onSave && settings.minutes == 0)
    {
        letGo();
        return Said::kNothing;
    }
    if (!waits) // first time
    {
        waits = true;
        timerFrom = quietSince = now.ms;
        seen = backedUp = now.changes;
    }
    if (now.changes != seen)
    {
        seen = now.changes;
        quietSince = now.ms;
        if (job != nullptr && ofWorkspace) // its files are about to change
            letGo();
    }
    if (!now.mayRun)
    {
        quietSince = now.ms;
        if (job != nullptr && !now.saving)
            letGo();
        return Said::kNothing;
    }
    if (job == nullptr)
    {
        if (now.ms - quietSince < kQuietMs || (notBefore != 0 && static_cast<int32_t>(now.ms - notBefore) < 0))
            return Said::kNothing;
        notBefore = 0;
        const bool isSaved = now.savedPath[0] != '\0';
        const bool due = settings.minutes != 0 && now.ms - timerFrom >= settings.minutes * 60000u;
        if (wantSaved && isSaved)
            ofWorkspace = false;
        else if (due && now.changes != backedUp)
            ofWorkspace = true;
        else
        {
            if (due) // nothing has changed
                timerFrom = now.ms;
            return Said::kNothing;
        }
        job = static_cast<ProjectJob*>(memory);
        jobOf = ofWorkspace ? now.changes : savedAt;
        job->start(ProjectJob::Op::kBackup, fs, ofWorkspace ? "Workspace" : now.savedPath, static_cast<uint8_t*>(memory) + sizeof(ProjectJob), host,
                   !ofWorkspace ? nullptr : isSaved ? now.savedPath : "Projects/Not saved yet");
        return Said::kNothing;
    }
    job->step();
    if (job->getState() == ProjectJob::State::kRunning)
        return Said::kNothing;
    const bool ok = job->getState() == ProjectJob::State::kDone;
    snprintf(said[0], sizeof(said[0]), "%s", ok ? job->line1() : "Automatic backup failed");
    snprintf(said[1], sizeof(said[1]), "%s", ok ? job->line2() : job->line1());
    const bool silent = ok && strstr(said[0], "has not changed") != nullptr;
    job->cancel(); // closes what an error has left open
    job = nullptr;
    if (!ok)
    {
        wantSaved |= !ofWorkspace;
        notBefore = (now.ms + kTryAgainMs) | 1;
        return Said::kFailed;
    }
    backedUp = jobOf;
    if (ofWorkspace)
        timerFrom = now.ms;
    else
        wantSaved = false;
    return silent ? Said::kNothing : Said::kDone;
}
#endif
