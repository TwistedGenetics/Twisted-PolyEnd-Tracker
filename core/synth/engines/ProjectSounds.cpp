// Twisted (TG-177): see ProjectSounds.h
#include "config.h"
#ifdef FEATURE_SYNTH

#include "CraftyTableRefs.h"
#include "CraftyTables.h"
#include "ProjectSounds.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <type_traits>

using project_engines::Kind;
using project_engines::Ref;

namespace project_sounds
{
namespace
{
constexpr uint32_t kId = 0x31534E54; // "TNS1"
struct Head
{
    uint32_t id;
    uint16_t entries, entryBytes;
    uint32_t bytes, check; // of everything behind the head
};
struct Saved // an Entry in the file
{
    uint8_t part, kind, here, fromPreset;
    uint16_t param;
    uint8_t isSet, reserved;
    int32_t type, value;
    float raw;
    uint32_t bytes, mark, at;
    char name[48];
    char path[168];
};
static_assert(sizeof(Saved) == 248 && sizeof(Head) == 16 && sizeof(Ref::name) == 48 && sizeof(Ref::path) == 168);

struct Work
{
    Entry was[kMost], now[kMost];
    float value[project_engines::kMaxParams];
    bool set[project_engines::kMaxParams];
    Ref found[kMost];
    uint8_t bytes[project_engines::kMostContent];
};
static_assert(sizeof(Work) <= kWorkBytes && std::is_trivially_destructible_v<Work>);

uint32_t sum(uint32_t h, const void* data, uint32_t n)
{
    for (const uint8_t* p = static_cast<const uint8_t*>(data); n > 0; n--)
        h = (h ^ *p++) * 16777619u;
    return h;
}
constexpr uint32_t kSumStart = 2166136261u;

uint32_t contentOf(const Entry& e) { return e.ref.here ? project_engines::contentBytes(e.ref.kind) : 0; }
bool sameNeed(const Entry& a, const Entry& b)
{
    return a.type == b.type && a.ref.part == b.ref.part && a.ref.kind == b.ref.kind && a.ref.param == b.ref.param && a.ref.value == b.ref.value;
}

// What the parts play now, into w.now
int list(FileSystem* fs, Parts& parts, Work& w)
{
    int n = 0;
    for (int part = 0; part < 3; part++)
    {
        int type, count;
        if (!parts.read(part, type, w.value, w.set, count))
            continue;
        const int k = project_engines::find(fs, type, w.value, w.set, count, w.found, kMost - n);
        for (int i = 0; i < k; i++)
        {
            Entry& e = w.now[n++];
            e = Entry();
            e.ref = w.found[i];
            e.ref.part = static_cast<uint8_t>(part);
            e.type = type;
            e.isSet = w.set[e.ref.param];
            e.raw = e.isSet ? w.value[e.ref.param] : 0.0f;
        }
    }
    return n;
}
} // namespace

int load(FileSystem* fs, const char* file, Entry* out, int max)
{
    auto [isOpen, h] = fs->openFile(file, FileSystem::kRead);
    if (!isOpen)
        return -1;
    Head head;
    const uint32_t size = static_cast<uint32_t>(fs->getFileSize(h));
    bool ok = fs->readFile(&head, sizeof(head), h) == static_cast<int32_t>(sizeof(head)) && head.id == kId && head.entries <= max &&
              head.entryBytes == sizeof(Saved) && head.bytes == size - sizeof(head);
    uint32_t check = kSumStart, left = ok ? head.bytes : 0;
    int n = 0;
    for (; n < (ok ? head.entries : 0) && ok; n++)
    {
        Saved s;
        ok = left >= sizeof(s) && fs->readFile(&s, sizeof(s), h) == static_cast<int32_t>(sizeof(s));
        if (!ok)
            break;
        check = sum(check, &s, sizeof(s));
        left -= sizeof(s);
        Entry& e = out[n];
        e = Entry();
        ok = s.part < 3 && s.kind < static_cast<uint8_t>(Kind::kKinds) && s.param < project_engines::kMaxParams && s.value >= 0;
        e.ref.part = s.part;
        e.ref.kind = static_cast<Kind>(s.kind);
        e.ref.here = s.here != 0;
        e.ref.fromPreset = s.fromPreset != 0;
        e.ref.param = s.param;
        e.ref.value = s.value;
        e.ref.bytes = s.bytes;
        e.ref.mark = s.mark;
        s.name[sizeof(s.name) - 1] = s.path[sizeof(s.path) - 1] = '\0';
        std::memcpy(e.ref.name, s.name, sizeof(s.name));
        std::memcpy(e.ref.path, s.path, sizeof(s.path));
        e.type = s.type;
        e.raw = s.raw;
        e.isSet = s.isSet != 0;
        e.at = s.at;
        ok = ok && (s.at == 0 || (s.at >= sizeof(Head) + head.entries * sizeof(Saved) && s.at <= size && size - s.at >= contentOf(e)));
    }
    uint8_t part[256];
    while (ok && left > 0)
    {
        const uint32_t k = left < sizeof(part) ? left : sizeof(part);
        ok = fs->readFile(part, k, h) == static_cast<int32_t>(k);
        check = sum(check, part, k);
        left -= k;
    }
    fs->closeFile(h);
    return ok && check == head.check ? n : -1;
}

bool content(FileSystem* fs, const char* file, const Entry& e, uint8_t* to)
{
    const uint32_t n = contentOf(e);
    if (e.at == 0 || n == 0)
        return false;
    auto [isOpen, h] = fs->openFile(file, FileSystem::kRead);
    if (!isOpen)
        return false;
    const bool ok = fs->seekFile(e.at, h) && fs->readFile(to, n, h) == static_cast<int32_t>(n);
    fs->closeFile(h);
    return ok;
}

bool save(FileSystem* fs, const char* file, const Entry* entries, int count, Source& source)
{
    // Under another name first: a power cut leaves the old one, or none
    char making[kMaxFilePathLen + 1];
    if (std::snprintf(making, sizeof(making), "%s.new", file) >= static_cast<int>(sizeof(making)))
        return false;
    if (fs->exists(making) && fs->exists(file) && fs->isSameData(making, file)) // a power cut while it got its name
        fs->dropName(making);
    auto [isOpen, h] = fs->openFile(making, FileSystem::kWriteCreateNew);
    if (!isOpen)
        return false;
    Head head{ kId, static_cast<uint16_t>(count), sizeof(Saved), 0, kSumStart };
    bool ok = fs->writeFile(&head, sizeof(head), h) == static_cast<int32_t>(sizeof(head));
    uint32_t at = sizeof(Head) + static_cast<uint32_t>(count) * sizeof(Saved);
    const auto write = [&, file = h](const void* data, uint32_t n)
    {
        head.check = sum(head.check, data, n);
        head.bytes += n;
        ok = ok && fs->writeFile(data, n, file) == static_cast<int32_t>(n);
    };
    for (int i = 0; i < count; i++)
    {
        const Entry& e = entries[i];
        Saved s;
        std::memset(&s, 0, sizeof(s));
        s.part = e.ref.part;
        s.kind = static_cast<uint8_t>(e.ref.kind);
        s.here = e.ref.here;
        s.fromPreset = e.ref.fromPreset;
        s.param = e.ref.param;
        s.isSet = e.isSet;
        s.type = e.type;
        s.value = e.ref.value;
        s.raw = e.raw;
        s.bytes = e.ref.bytes;
        s.mark = e.ref.mark;
        s.at = contentOf(e) > 0 ? at : 0;
        at += contentOf(e);
        std::snprintf(s.name, sizeof(s.name), "%s", e.ref.name);
        std::snprintf(s.path, sizeof(s.path), "%s", e.ref.path);
        write(&s, sizeof(s));
    }
    for (int i = 0; i < count && ok; i++)
        if (const uint32_t n = contentOf(entries[i]); n > 0)
        {
            ok = source.content(i, source.buffer);
            write(source.buffer, n);
        }
    ok = ok && fs->seekFile(0, h) && fs->writeFile(&head, sizeof(head), h) == static_cast<int32_t>(sizeof(head));
    fs->closeFile(h);
    ok = ok && (!fs->exists(file) || fs->remove(file)) && fs->rename(making, file);
    if (!ok && fs->exists(making))
        fs->remove(making);
    return ok;
}

//------------------------------------------------------------------------------ a project was opened, or the card's lists read again
Result put(FileSystem* fs, const char* file, Parts& parts, void* work)
{
    using namespace project_engines;
    Work& w = *static_cast<Work*>(work);
    Result result;
    const int n = load(fs, file, w.was, kMost);
    for (int part = 0; part < 3; part++)
    {
        int type, count;
        if (!parts.read(part, type, w.value, w.set, count))
            continue;
        for (int i = 0; i < n; i++)
        {
            const Entry& e = w.was[i];
            const Ref& r = e.ref;
            // The part plays something else by now, or an older firmware has changed it: its number counts
            if (r.part != part || e.type != type || r.param >= count || w.set[r.param] != e.isSet || (e.isSet && w.value[r.param] != e.raw) || !r.here)
                continue;
            int place = -1;
            if (r.kind == Kind::kTable)
            {
                const char* const path = twisted_tables::path(r.value);
                if (path != nullptr && strcasecmp(path, r.path) == 0)
                    continue; // its own file, or it is missing
                crafty_banks::TableRef wanted{};
                std::snprintf(wanted.path, sizeof(wanted.path), "%s", r.path);
                wanted.bytes = r.bytes;
                wanted.crc = r.mark;
                const auto fit = crafty_library::tableIdOf(fs, wanted, place);
                if (fit == crafty_library::TableFit::kNotRead)
                    continue;
                if (fit != crafty_library::TableFit::kSame && fit != crafty_library::TableFit::kMoved && fit != crafty_library::TableFit::kAmbiguous)
                {
                    place = twisted_tables::reserve(r.path); // Missing, by its name: never another file
                    result.lost++;
                    if (place <= 0)
                        continue;
                }
                else
                    result.moved++;
            }
            else
            {
                if (!project_sounds::content(fs, file, e, w.bytes))
                    continue;
                place = findContent(r.kind, w.bytes, r.value);
                if (place == r.value)
                    continue;
                if (place >= 0)
                    result.moved++;
                else
                {
                    place = project_engines::keep(r.kind, part, w.bytes);
                    result.kept += place >= 0;
                    result.lost += place < 0;
                    if (place < 0) // every place is taken: the first of the factory's, and the player is told. Never another of the card's
                    {
                        parts.write(part, r.param, r.kind == Kind::kBank ? 1.0f : 0.0f);
                        continue;
                    }
                }
            }
            if (place != r.value || !e.isSet)
                parts.write(part, r.param, paramValue(r, place));
        }
    }
    return result;
}

bool record(FileSystem* fs, const char* file, Parts& parts, void* work)
{
    Work& w = *static_cast<Work*>(work);
    const int before = load(fs, file, w.was, kMost), n = list(fs, parts, w);
    bool same = before == n;
    for (int i = 0; i < n; i++)
    {
        Entry& e = w.now[i];
        e.at = 0;
        const Entry* old = nullptr;
        for (int k = 0; k < before && old == nullptr; k++)
            old = sameNeed(e, w.was[k]) ? &w.was[k] : nullptr;
        if (!e.ref.here && old != nullptr && old->ref.here) // not on the card at the moment: what is known of it stays
        {
            const float raw = e.raw;
            const bool isSet = e.isSet;
            e = *old;
            e.raw = raw;
            e.isSet = isSet;
        }
        same = same && old != nullptr && old == &w.was[i] && old->raw == e.raw && old->isSet == e.isSet && old->ref.here == e.ref.here &&
               old->ref.mark == e.ref.mark && std::strcmp(old->ref.path, e.ref.path) == 0;
        if (same && contentOf(e) > 0 && e.at == 0) // the same place: also the same sound?
            same = content(fs, file, *old, w.bytes) && project_engines::findContent(e.ref.kind, w.bytes, e.ref.value) == e.ref.value;
    }
    if (same)
        return true;
    if (n == 0)
        return !fs->exists(file) || fs->remove(file);
    struct Now : Source
    {
        FileSystem* fs;
        const char* file;
        const Entry* entries;
        bool content(int i, uint8_t* to) override
        {
            const Entry& e = entries[i];
            return e.at != 0 ? project_sounds::content(fs, file, e, to) : project_engines::content(e.ref.kind, e.ref.value, to);
        }
    } source;
    source.buffer = w.bytes;
    source.fs = fs;
    source.file = file;
    source.entries = w.now;
    return save(fs, file, w.now, n, source);
}
} // namespace project_sounds
#endif
