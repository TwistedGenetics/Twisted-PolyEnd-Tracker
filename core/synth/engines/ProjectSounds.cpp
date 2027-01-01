// Twisted (TG-177): see ProjectSounds.h
#include "config.h"
#ifdef FEATURE_SYNTH

#include "CraftyTableRefs.h"
#include "CraftyTables.h"
#include "KeepStreaming.h"
#include "ProjectSounds.h"
#include "cr_section_macros.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <type_traits>
#include <utility>

using project_engines::Kind;
using project_engines::Ref;

namespace project_sounds
{
namespace
{
constexpr uint32_t kId = 0x32534E54; // "TNS2"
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
    uint8_t isSet, flags; // flags: kStandIn ...
    int32_t type, value;
    float raw;
    uint32_t bytes, mark, at, whole;
    float before;
    char name[48];
    char path[168];
};
static_assert(sizeof(Saved) == 256 && sizeof(Head) == 16 && sizeof(Ref::name) == 48 && sizeof(Ref::path) == 168);

enum : uint8_t
{
    kStandIn = 1,
    kHadBefore = 2,
    kBeforeSet = 4
};

// What put() did to the parts since the record was written
struct Change
{
    uint8_t part;
    bool fromSet, standIn;
    uint16_t param;
    float from, to;
};
__NOINIT(EXTERNAL_RAM) Change changes[kMost]; // no constructor
int changeCount = 0;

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

// out: may be nullptr
static int read(FileSystem* fs, const char* file, Entry* out, int max)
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
        Entry one;
        Entry& e = out != nullptr ? out[n] : one;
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
        e.ref.whole = s.whole;
        e.standIn = s.flags & kStandIn;
        e.hadBefore = s.flags & kHadBefore;
        e.beforeSet = s.flags & kBeforeSet;
        e.before = s.before;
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

int load(FileSystem* fs, const char* file, Entry* out, int max) { return read(fs, file, out, max); }

namespace
{
using Name = char[kMaxFilePathLen + 1];
bool named(Name& to, const char* file, const char* end) { return std::snprintf(to, sizeof(Name), "%s%s", file, end) < static_cast<int>(sizeof(Name)); }
bool whole(FileSystem* fs, const char* file) { return fs->exists(file) && read(fs, file, nullptr, kMost) >= 0; }

// A name for a new file. After a power cut during a rename two names may have the same data, which must outlive one of them
bool freeName(FileSystem* fs, const char* name, const char* file)
{
    if (!fs->exists(name))
        return true;
    Name other;
    for (const char* end : { "", kTwin, kMaking })
        if (named(other, file, end) && std::strcmp(other, name) != 0 && fs->exists(other) && fs->isSameData(name, other))
            return fs->dropName(name);
    return fs->remove(name);
}
// Written, closed and read again
bool duplicate(FileSystem* fs, const char* from, const char* to)
{
    auto [isFrom, a] = fs->openFile(from, FileSystem::kRead);
    if (!isFrom)
        return false;
    auto [isOpen, b] = fs->openFile(to, FileSystem::kWriteCreateNew);
    bool ok = isOpen;
    uint8_t part[256];
    for (int32_t n = 1; ok && n > 0;)
    {
        n = fs->readFile(part, sizeof(part), a);
        ok = n >= 0 && (n == 0 || fs->writeFile(part, n, b) == n);
    }
    if (isOpen)
        fs->closeFile(b);
    fs->closeFile(a);
    return ok && whole(fs, to);
}
// kMaking is whole: it becomes `file`, and a copy of it the twin
bool twin(FileSystem* fs, const char* file)
{
    Name making, to;
    if (!named(making, file, kMaking) || !named(to, file, kTwin) || !freeName(fs, making, file))
        return false;
    const bool ok = duplicate(fs, file, making) && freeName(fs, to, file) && fs->rename(making, to);
    if (!ok)
        (void)freeName(fs, making, file); // `file` is whole
    return ok;
}
bool takePlace(FileSystem* fs, const char* file)
{
    Name making;
    // From here to the end of the rename kMaking is the whole one, also when the card fails
    if (!named(making, file, kMaking) || !freeName(fs, file, file) || !fs->rename(making, file))
        return false;
    (void)twin(fs, file); // no room: the one before stays, or none
    return true;
}
} // namespace

Health best(FileSystem* fs, const char* file, char* from, int size)
{
    bool any = false;
    for (const char* end : { "", kMaking, kTwin })
    {
        if (std::snprintf(from, size, "%s%s", file, end) >= size)
            return Health::kDamaged;
        if (!fs->exists(from))
            continue;
        if (read(fs, from, nullptr, kMost) >= 0)
            return Health::kGood;
        any |= end != kMaking; // a part of the first one ever: there was none before
    }
    std::snprintf(from, size, "%s", file);
    return any ? Health::kDamaged : Health::kNone;
}

Health mend(FileSystem* fs, const char* file)
{
    Name from;
    const Health h = best(fs, file, from, sizeof(from));
    if (h != Health::kGood)
        return h;
    Name making, other;
    if (!named(making, file, kMaking) || !named(other, file, kTwin))
        return Health::kDamaged;
    if (std::strcmp(from, file) == 0)
    {
        if (fs->exists(making) || !fs->exists(other)) // the power went before the twin was there
            (void)twin(fs, file);
        return h;
    }
    if (std::strcmp(from, making) == 0)
        return takePlace(fs, file) ? h : Health::kDamaged;
    // The twin: a copy of it gets the name, it stays itself until that is done
    return freeName(fs, making, file) && duplicate(fs, from, making) && takePlace(fs, file) ? h : Health::kDamaged;
}

bool clear(FileSystem* fs, const char* file)
{
    bool ok = true;
    Name name;
    for (const char* end : { kMaking, kTwin, "" })
        ok = ok && named(name, file, end) && (!fs->exists(name) || freeName(fs, name, file));
    return ok;
}

// The project has a record, but not a whole one: the workspace has to know that
static bool tellDamaged(FileSystem* fs, const char* file)
{
    auto [isOpen, h] = fs->openFile(file, FileSystem::kWriteCreateNew);
    const bool ok = isOpen && fs->writeFile("damaged", 7, h) == 7;
    if (isOpen)
        fs->closeFile(h);
    return ok;
}

bool copy(FileSystem* fs, const char* from, const char* to, bool opening)
{
    Name source, making;
    const Health h = best(fs, from, source, sizeof(source));
    if (h == Health::kNone)
        return clear(fs, to);
    if (h == Health::kGood && named(making, to, kMaking) && freeName(fs, making, to))
    {
        if (duplicate(fs, source, making))
            return takePlace(fs, to);
        (void)freeName(fs, making, to);
    }
    if (opening)
        return clear(fs, to) && tellDamaged(fs, to) && false;
    Name there;
    if (h == Health::kDamaged && best(fs, to, there, sizeof(there)) == Health::kNone)
        (void)tellDamaged(fs, to);
    return false;
}

uint32_t wholeMark(FileSystem* fs, const char* path, uint8_t* io)
{
    auto [isOpen, h] = fs->openFile(path, FileSystem::kRead);
    if (!isOpen)
        return 0;
    uint32_t check = kSumStart, left = static_cast<uint32_t>(fs->getFileSize(h));
    bool ok = left > 0;
    while (ok && left > 0)
    {
        const uint32_t n = left < 4096 ? left : 4096;
        ok = fs->readFile(io, n, h) == static_cast<int32_t>(n);
        check = ok ? sum(check, io, n) : 0;
        left -= n;
        keepStreaming();
    }
    fs->closeFile(h);
    return !ok ? 0 : check != 0 ? check : 1;
}

static uint32_t wholeMark(FileSystem* fs, int id, uint8_t* io)
{
    char full[340];
    twisted_tables::fullPath(id, full, sizeof(full));
    return wholeMark(fs, full, io);
}

Table findTable(FileSystem* fs, const Ref& r, bool whole, uint8_t* io, int& id)
{
    using crafty_library::TableFit;
    id = 0;
    if (!twisted_tables::known())
        return Table::kNotRead;
    const int there = twisted_tables::idOf(r.path);
    const bool isThere = there > 0 && twisted_tables::isPresent(there);
    if (r.bytes == 0) // it was missing when the project was saved: only its path is known
    {
        id = there;
        return isThere ? Table::kFound : Table::kMissing;
    }
    crafty_banks::TableRef wanted{};
    std::snprintf(wanted.path, sizeof(wanted.path), "%s", r.path);
    wanted.bytes = r.bytes;
    wanted.crc = r.mark;
    const TableFit fit = crafty_library::tableIdOf(fs, wanted, id);
    if ((fit == TableFit::kSame || fit == TableFit::kMoved || fit == TableFit::kAmbiguous) && (!whole || r.whole == 0 || wholeMark(fs, id, io) == r.whole))
        return Table::kFound;
    if (id > 0 && fit != TableFit::kChanged) // one that only looks like it: go on, the right one may be in another folder
    {
        const auto name = [](const char* path) { const char* const s = std::strrchr(path, '/'); return s != nullptr ? s + 1 : path; };
        for (int i = 1, looked = 0; i <= twisted_tables::total() && looked < 64; i++)
        {
            const char* const path = twisted_tables::path(i);
            if (i == id || path == nullptr || !twisted_tables::isPresent(i) || strcasecmp(name(path), name(r.path)) != 0)
                continue;
            looked++;
            if (wholeMark(fs, i, io) == r.whole)
            {
                id = i;
                return Table::kFound;
            }
        }
    }
    id = 0;
    return isThere ? Table::kChanged : Table::kMissing;
}

bool isPending() { return changeCount > 0; }
void forget() { changeCount = 0; }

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
    Name making;
    if (!named(making, file, kMaking) || !freeName(fs, making, file))
        return false;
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
        s.whole = e.ref.whole;
        s.flags = (e.standIn ? kStandIn : 0) | (e.hadBefore ? kHadBefore : 0) | (e.beforeSet ? kBeforeSet : 0);
        s.before = e.before;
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
    if (ok && whole(fs, making))
        return takePlace(fs, file);
    (void)freeName(fs, making, file); // the one before stays
    return false;
}

//------------------------------------------------------------------------------ a project was opened, or the card's lists read again
static Change* changeOf(int part, int param)
{
    for (int i = 0; i < changeCount; i++)
        if (changes[i].part == part && changes[i].param == param)
            return &changes[i];
    return nullptr;
}
// The part's parameter is still as the record has it, or as put() has left it since
static bool isOf(const Entry& e, int type, const Work& w, int count)
{
    const int p = e.ref.param;
    if (e.type != type || p >= count)
        return false;
    if (w.set[p] == e.isSet && (!e.isSet || w.value[p] == e.raw))
        return true;
    const Change* const c = changeOf(e.ref.part, p);
    return c != nullptr && c->fromSet == e.isSet && (!e.isSet || c->from == e.raw) && w.set[p] && w.value[p] == c->to;
}

Result put(FileSystem* fs, const char* file, Parts& parts, void* work, bool opening, bool whole)
{
    using namespace project_engines;
    Work& w = *static_cast<Work*>(work);
    Result result;
    const Health health = mend(fs, file);
    const int n = health == Health::kGood ? load(fs, file, w.was, kMost) : 0;
    result.damaged = health == Health::kDamaged || n < 0;
    for (int part = 0; part < 3 && n > 0; part++)
    {
        int type, count;
        if (!parts.read(part, type, w.value, w.set, count))
            continue;
        bool presetLost = false;
        for (int i = 0; i < n; i++)
        {
            const Entry& e = w.was[i];
            const Ref& r = e.ref;
            if (r.part != part)
                continue;
            // The part plays something else by now, or an older firmware has changed it: its number counts
            bool mine = isOf(e, type, w, count), old = false;
            if (!mine && opening && e.hadBefore && e.type == type && r.param < count) // the power went before the patch was written
                mine = old = w.set[r.param] == e.beforeSet && (!e.beforeSet || w.value[r.param] == e.before);
            if (!mine || (r.fromPreset && presetLost))
                continue;
            const Change* const done = changeOf(part, r.param);
            const bool isSet = w.set[r.param], isStandIn = old || (done != nullptr ? done->standIn : e.standIn);
            const float raw = w.value[r.param];
            const auto change = [&](float v, bool standIn)
            {
                Change* c = changeOf(part, r.param);
                const bool same = isSet && raw == v;
                if (c == nullptr)
                {
                    if (same && standIn == e.standIn && !old)
                        return;
                    if (changeCount >= kMost)
                        return;
                    c = &changes[changeCount++];
                    *c = Change{ static_cast<uint8_t>(part), e.isSet, standIn, r.param, e.raw, v };
                }
                c->to = v;
                c->standIn = standIn;
                if (!same)
                    parts.write(part, r.param, v);
            };
            if (r.kind == Kind::kTable)
            {
                if (r.path[0] == '\0')
                    continue;
                int id;
                const Table t = findTable(fs, r, whole, w.bytes, id);
                if (t == Table::kNotRead)
                    continue;
                if (t == Table::kFound)
                {
                    result.moved += !isSet || std::lround(raw) != id;
                    change(static_cast<float>(id), false);
                    continue;
                }
                // Its own number, as long as no other file has it: then it also comes back by itself. Otherwise none
                result.lost++;
                const int there = twisted_tables::idOf(r.path);
                change(t == Table::kMissing ? static_cast<float>(there > 0 ? there : twisted_tables::reserve(r.path)) : 0.0f, true);
                continue;
            }
            if (!r.here)
                continue;
            const bool known = project_sounds::content(fs, file, e, w.bytes);
            int place = known ? findContent(r.kind, w.bytes, r.value) : -1;
            if (place >= 0)
            {
                if (place == r.value && !isStandIn && (done == nullptr))
                    continue;
                result.moved += place != r.value;
            }
            else
            {
                place = known ? project_engines::keep(r.kind, part, w.bytes) : -1;
                result.kept += place >= 0;
            }
            if (place < 0) // every place is taken: the first of the factory's, and the player is told. Never another of the card's
            {
                result.lost++;
                presetLost |= r.kind == Kind::kPreset;
                change(r.kind == Kind::kBank ? 1.0f : 0.0f, true);
                continue;
            }
            change(paramValue(r, place), false);
        }
    }
    return result;
}

static bool sameEntry(const Entry& a, const Entry& b)
{
    return a.type == b.type && a.ref.part == b.ref.part && a.ref.kind == b.ref.kind && a.ref.param == b.ref.param && a.ref.value == b.ref.value &&
           a.ref.here == b.ref.here && a.ref.fromPreset == b.ref.fromPreset && a.ref.bytes == b.ref.bytes && a.ref.mark == b.ref.mark &&
           a.ref.whole == b.ref.whole && a.raw == b.raw && a.isSet == b.isSet && a.standIn == b.standIn && std::strcmp(a.ref.path, b.ref.path) == 0;
}

bool record(FileSystem* fs, const char* file, Parts& parts, void* work)
{
    Work& w = *static_cast<Work*>(work);
    const Health health = mend(fs, file);
    if (health == Health::kDamaged)
        return true; // what the numbers mean on this card may be wrong: nothing is written over it (File Manager: Relink Missing)
    const int before = health == Health::kGood ? load(fs, file, w.was, kMost) : 0;
    if (before < 0)
        return false;
    int n = list(fs, parts, w);
    for (int part = 0; part < 3; part++)
    {
        int type, count;
        if (!parts.read(part, type, w.value, w.set, count))
            continue;
        bool presetLost = false;
        for (int k = 0; k < before; k++)
        {
            const Entry& old = w.was[k];
            if (old.ref.part != part || !isOf(old, type, w, count))
                continue; // the player chose something else
            const Change* const c = changeOf(part, old.ref.param);
            const bool standIn = c != nullptr ? c->standIn : old.standIn;
            Entry* now = nullptr;
            for (int i = 0; i < n && now == nullptr; i++)
                now = w.now[i].ref.part == part && w.now[i].ref.param == old.ref.param && w.now[i].ref.kind == old.ref.kind ? &w.now[i] : nullptr;
            // The original stays: while something else plays for it, and when it has vanished or changed under the same number
            bool keep = standIn || (old.ref.fromPreset && presetLost);
            if (!keep && now != nullptr && old.ref.here)
                keep = !now->ref.here || (old.ref.kind == Kind::kTable && (now->ref.mark != old.ref.mark || now->ref.bytes != old.ref.bytes));
            presetLost |= standIn && old.ref.kind == Kind::kPreset;
            if (keep)
            {
                if (now == nullptr && n >= kMost)
                    return false;
                Entry& e = now != nullptr ? *now : w.now[n++];
                e = old;
                e.standIn = standIn;
                e.isSet = w.set[old.ref.param];
                e.raw = e.isSet ? w.value[old.ref.param] : 0.0f;
                now = &e;
            }
            else if (now == nullptr)
                continue;
            else
            {
                now->at = 0;
                if (now->ref.kind == Kind::kTable)
                    now->ref.whole = old.ref.whole;
            }
            now->hadBefore = c != nullptr || old.hadBefore;
            now->beforeSet = c != nullptr ? c->fromSet : old.beforeSet;
            now->before = c != nullptr ? c->from : old.before;
        }
    }
    for (int i = 1; i < n; i++) // by part and parameter
        for (int k = i; k > 0 && (w.now[k].ref.part << 16 | w.now[k].ref.param) < (w.now[k - 1].ref.part << 16 | w.now[k - 1].ref.param); k--)
            std::swap(w.now[k], w.now[k - 1]);
    bool same = before == n && health == Health::kGood && changeCount == 0;
    for (int i = 0; i < n; i++)
    {
        Entry& e = w.now[i];
        if (e.ref.kind == Kind::kTable && e.ref.here && e.ref.whole == 0)
            e.ref.whole = wholeMark(fs, e.ref.value, w.bytes);
        same = same && sameEntry(e, w.was[i]);
        if (same && contentOf(e) > 0 && e.at == 0) // the same place: also the same sound?
            same = content(fs, file, w.was[i], w.bytes) && project_engines::findContent(e.ref.kind, w.bytes, e.ref.value) == e.ref.value;
    }
    if (same)
        return true;
    if (n == 0)
    {
        if (!clear(fs, file))
            return false;
        forget();
        return true;
    }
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
    if (!save(fs, file, w.now, n, source))
        return false;
    forget();
    return true;
}
} // namespace project_sounds
#endif
