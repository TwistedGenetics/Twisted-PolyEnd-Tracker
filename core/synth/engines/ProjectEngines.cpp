// Twisted (TG-165): see ProjectEngines.h
#include "config.h"
#ifdef FEATURE_SYNTH

#include "ProjectEngines.h"

#include "CraftyBanks.h"
#include "CraftyPatchModel.h"
#include "CraftyTableRefs.h"
#include "CraftyTables.h"
#include "CraftyUser.h"
#include "PolySynth/config.h"

extern "C" {
#include "crafty/cr_inst.h"
#include "crafty/cr_user.h"
}

#include <cmath>
#include <cstdio>
#include <cstring>

namespace twisted_dx // FmSynthVoice.cpp
{
int factory();
int places();
bool settled();
bool known();
const uint8_t* voice(int place);
uint32_t generation();
int ownPlace(int part);
int keep(int part, const uint8_t* packed);
void readAgain();
} // namespace twisted_dx

namespace project_engines
{
static_assert(kMostContent == CR_SECTOR);
namespace
{
constexpr uint32_t kVoiceBytes = 128; // a packed DX7 voice
using polysynth::InstrumentTypeId;

struct Patch
{
    const float* value;
    const bool* set;
    int count;
    int at(int i, int otherwise = 0) const { return i >= 0 && i < count && set[i] ? static_cast<int>(std::lround(value[i])) : otherwise; }
};
struct Out
{
    Ref* refs;
    int n, max;
    Ref* add(Kind kind, int param, int value)
    {
        if (n >= max)
            return nullptr;
        Ref& r = refs[n++] = Ref();
        r.kind = kind;
        r.param = static_cast<uint16_t>(param);
        r.value = value;
        return &r;
    }
};
template<size_t N> void put(char (&to)[N], const char* from)
{
    std::snprintf(to, N, "%s", from);
}

// ---------------------------------------------------------------- CRAFTY. Its patch values are the parameters from 1 on
constexpr int kPresetParam = 0;
constexpr int kTableParam = CR_NP + 1; // Table 1 File, Table 2 File
constexpr int bankParam(int wave) { return (wave ? CR_W2BANK : CR_W1BANK) + 1; }

const cr_ubank_t* bankAt(const uint8_t* area, int place)
{
    return cr_user_bank(area, static_cast<uint32_t>(place));
}
const uint8_t* presetAt(const uint8_t* area, int place)
{
    return cr_user_saved(area, static_cast<uint32_t>(place) + CR_NFACTORY) ? area + CR_FL_PRESETS + place * CR_PATCH_BYTES : nullptr;
}

void craftyNeeds(FileSystem* fs, const Patch& p, Out& out)
{
    const uint8_t* area = twistedCraftyUserArea();
    const int slot = std::clamp(p.at(kPresetParam), 0, static_cast<int>(CR_NPRESET) - 1);
    cr_patch_t base;
    (void)cr_preset_get(area, static_cast<uint32_t>(slot), &base);
    if (slot >= static_cast<int>(CR_NFACTORY))
    {
        const int place = slot - static_cast<int>(CR_NFACTORY);
        if (Ref* r = out.add(Kind::kPreset, kPresetParam, place))
        {
            r->here = area != nullptr && presetAt(area, place) != nullptr;
            std::snprintf(r->name, sizeof(r->name), r->here ? "user preset U%d %.12s" : "user preset U%d", place + 1, base.name);
        }
    }
    for (int wave = 0; wave < 2; wave++)
    {
        bool plays = false; // the file, in place of the bank
        if (const int id = p.at(kTableParam + wave); id > 0)
        {
            if (Ref* r = out.add(Kind::kTable, kTableParam + wave, id))
            {
                crafty_banks::TableRef file;
                const auto fit = crafty_library::tableRefOf(fs, id, file);
                const char* path = twisted_tables::path(id);
                plays = r->here = fit == crafty_library::TableFit::kSame;
                put(r->path, r->here ? file.path : path != nullptr ? path : "");
                r->bytes = file.bytes;
                r->mark = file.crc;
                const char* end = std::strrchr(r->path, '/');
                path != nullptr ? put(r->name, end ? end + 1 : r->path) : (void)std::snprintf(r->name, sizeof(r->name), "wavetable file number %d", id);
            }
        }
        const int param = bankParam(wave), id = wave ? CR_W2BANK : CR_W1BANK;
        const int value = polysynth::crafty_model::finalValue(id, base.p[id], static_cast<float>(p.at(param)));
        const int place = static_cast<int>(cr_bank_of(static_cast<uint32_t>(value), wave)) - static_cast<int>(CR_NBANK);
        if (!plays && place >= 0)
            if (Ref* r = out.add(Kind::kBank, param, place))
            {
                const cr_ubank_t* bank = area != nullptr ? bankAt(area, place) : nullptr;
                r->here = bank != nullptr;
                r->fromPreset = p.at(param) <= 0;
                std::snprintf(r->name, sizeof(r->name), r->here ? "user bank %d %.14s" : "user bank %d", place + 1, r->here ? bank->name : "");
            }
    }
}

// ---------------------------------------------------------------- DX7
void dx7Needs(FileSystem*, const Patch& p, Out& out)
{
    const int place = p.at(0) - twisted_dx::factory();
    if (place < 0)
        return;
    if (Ref* r = out.add(Kind::kVoice, 0, place))
    {
        const uint8_t* v = twisted_dx::voice(place);
        r->here = v != nullptr;
        char name[11] = {};
        if (v != nullptr)
            std::memcpy(name, v + 118, 10);
        for (char& c : name)
            if (c != 0 && (c < ' ' || c > '~'))
                c = ' ';
        if (place >= twisted_dx::ownPlace(0))
            std::snprintf(r->name, sizeof(r->name), "DX7 voice %s (kept in the project)", r->here ? name : "?");
        else
            std::snprintf(r->name, sizeof(r->name), r->here ? "DX7 voice B%d-%02d %s" : "DX7 voice B%d-%02d", place / 32 + 1, place % 32 + 1, name);
    }
}

// ---------------------------------------------------------------- the list
struct Engine
{
    InstrumentTypeId type;
    const char* name;
    void (*needs)(FileSystem*, const Patch&, Out&); // nullptr: nothing but its patch
};
constexpr Engine kEngines[] = {
    { InstrumentTypeId::kSimpleAnalogSynth, "ACD", nullptr }, { InstrumentTypeId::kFatAnalogSynth, "FAT", nullptr },
    { InstrumentTypeId::kVASynth, "VAP", nullptr },           { InstrumentTypeId::kFMSynth, "WTFM", nullptr },
    { InstrumentTypeId::kDrumSynth, "PERC", nullptr },        { InstrumentTypeId::kShapingSynth, "DIRT", nullptr },
    { InstrumentTypeId::kChiptuneSynth, "CHIP", nullptr },    { InstrumentTypeId::kReeseSynth, "REESE", nullptr },
    { InstrumentTypeId::kCraftySynth, "CRAFTY", craftyNeeds }, { InstrumentTypeId::kSubSynth, "SUB", nullptr },
    { InstrumentTypeId::kJunoSynth, "JUNO", nullptr },        { InstrumentTypeId::kFmSynth, "DX7", dx7Needs },
    { InstrumentTypeId::kSub2Synth, "SUB2", nullptr },
};
constexpr const char* kKindNames[] = { "wavetable", "craftybank", "craftypreset", "dx7voice" };
static_assert(std::size(kKindNames) == static_cast<size_t>(Kind::kKinds));

const Engine* engine(int type)
{
    for (const Engine& e : kEngines)
        if (static_cast<int>(e.type) == type)
            return &e;
    return nullptr;
}
} // namespace

const char* kindName(Kind k) { return kKindNames[static_cast<int>(k)]; }
bool kindOf(const char* name, Kind& k)
{
    for (size_t i = 0; i < std::size(kKindNames); i++)
        if (std::strcmp(name, kKindNames[i]) == 0)
        {
            k = static_cast<Kind>(i);
            return true;
        }
    return false;
}

bool ready() { return twisted_tables::known() && twistedCraftyUserArea() != nullptr && twisted_dx::known(); }

const char* engineName(int type)
{
    const Engine* e = engine(type);
    return e != nullptr ? e->name : nullptr;
}

int find(FileSystem* fs, int type, const float* value, const bool* set, int count, Ref* out, int max)
{
    const Engine* e = engine(type);
    if (e == nullptr || e->needs == nullptr)
        return 0;
    Out o{ out, 0, max };
    e->needs(fs, { value, set, count }, o);
    return o.n;
}

uint32_t contentBytes(Kind kind)
{
    return kind == Kind::kVoice ? 128u : kind == Kind::kPreset ? CR_PATCH_BYTES : kind == Kind::kBank ? CR_SECTOR : 0u;
}
static int places(Kind kind) { return kind == Kind::kVoice ? twisted_dx::places() : static_cast<int>(kind == Kind::kPreset ? CR_NUSER : CR_NUBANK); }
static uint32_t placeInFile(Kind kind, int place) { return kind == Kind::kPreset ? CR_FL_PRESETS + place * CR_PATCH_BYTES : CR_FL_BANKS + place * CR_SECTOR; }
static bool isContent(Kind kind, const uint8_t* b)
{
    return kind == Kind::kPreset ? b[109] == CR_PATCH_MAGIC && b[110] == CR_PATCH_VER : kind == Kind::kBank ? b[0] == CR_UBANK_MAGIC && b[1] == 1u : true;
}
static const uint8_t* at(Kind kind, int place)
{
    if (kind == Kind::kVoice)
        return twisted_dx::voice(place);
    if (place < 0 || place >= places(kind))
        return nullptr;
    const uint8_t* area = twistedCraftyUserArea();
    return area != nullptr && isContent(kind, area + placeInFile(kind, place)) ? area + placeInFile(kind, place) : nullptr;
}
bool content(Kind kind, int place, uint8_t* out)
{
    const uint8_t* from = at(kind, place);
    if (from != nullptr)
        std::memcpy(out, from, contentBytes(kind));
    return from != nullptr;
}
int findContent(Kind kind, const uint8_t* bytes, int first)
{
    // a bank's name says nothing about its sound
    const size_t skip = kind == Kind::kBank ? offsetof(cr_ubank_t, w) : 0, n = kind == Kind::kBank ? sizeof(cr_ubank_t::w) : contentBytes(kind);
    const auto same = [&](int i)
    {
        const uint8_t* here = at(kind, i);
        return here != nullptr && std::memcmp(here + skip, bytes + skip, n) == 0;
    };
    if (same(first))
        return first;
    for (int i = 0; i < places(kind); i++)
        if (same(i))
            return i;
    return -1;
}
// The kept banks and presets, a bit for each place
static uint32_t kept[2][4];
static uint32_t* keptBits(Kind kind) { return kept[kind == Kind::kPreset]; }
bool isKept(Kind kind, int place)
{
    if (kind == Kind::kVoice)
        return place >= twisted_dx::ownPlace(0);
    return kind != Kind::kTable && place >= 0 && place < 128 && (keptBits(kind)[place / 32] >> (place % 32) & 1);
}
int emptyPlace(Kind kind, int part)
{
    if (kind == Kind::kVoice)
        return twisted_dx::ownPlace(part);
    // From the top: the WAV files of the wavetable folder fill the free banks from the bottom
    for (int i = kind == Kind::kTable ? -1 : places(kind) - 1; i >= 0; i--)
        if (at(kind, i) == nullptr)
            return i;
    return -1;
}
int keep(Kind kind, int part, const uint8_t* bytes)
{
    if (kind == Kind::kVoice)
        return twisted_dx::keep(part, bytes);
    const int place = isContent(kind, bytes) ? emptyPlace(kind, part) : -1;
    if (place < 0)
        return -1;
    keptBits(kind)[place / 32] |= 1u << (place % 32);
    twistedCraftyPlace(placeInFile(kind, place), bytes, contentBytes(kind));
    return place;
}
void forgetKept()
{
    for (int part = 0; part < 3; part++)
        twisted_dx::keep(part, nullptr);
    for (const Kind kind : { Kind::kBank, Kind::kPreset })
        for (int i = 0; i < places(kind); i++)
            if (isKept(kind, i))
                twistedCraftyPlace(placeInFile(kind, i), nullptr, contentBytes(kind));
    std::memset(kept, 0, sizeof(kept));
}
uint32_t generation()
{
    static uint32_t seen = 0;
    if (twistedCraftyGeneration() != seen) // the area was read anew: what was kept in it is gone
    {
        seen = twistedCraftyGeneration();
        std::memset(kept, 0, sizeof(kept));
    }
    return seen + twisted_dx::generation();
}

float paramValue(const Ref& r, int place)
{
    switch (r.kind)
    {
        case Kind::kTable: return static_cast<float>(place);
        case Kind::kPreset: return static_cast<float>(place + static_cast<int>(CR_NFACTORY));
        case Kind::kVoice: return static_cast<float>(place + twisted_dx::factory());
        default: // the choice whose value is this bank (0 is "as the preset")
            for (int i = 0, id = r.param - 1; i < polysynth::crafty_model::choiceCount(id); i++)
                if (static_cast<int>(cr_bank_of(static_cast<uint32_t>(polysynth::crafty_model::choiceValue(id, i)), id == CR_W2BANK)) == place + static_cast<int>(CR_NBANK))
                    return static_cast<float>(i + 1);
            return 0.0f;
    }
}

void rescan()
{
    twisted_tables::rescanNow();
    twistedCraftyReadAgain();
    twisted_dx::readAgain();
}
bool placesSettled() { return ready() && twistedCraftyUserSettled() && twisted_dx::settled(); }
bool playsKept(int type, float first)
{
    const int v = static_cast<int>(std::lround(first));
    return type == static_cast<int>(InstrumentTypeId::kFmSynth)      ? isKept(Kind::kVoice, v - twisted_dx::factory())
           : type == static_cast<int>(InstrumentTypeId::kCraftySynth) ? isKept(Kind::kPreset, v - static_cast<int>(CR_NFACTORY))
                                                                     : false;
}
bool settled() { return ready() && !twisted_tables::scanning() && twistedCraftyUserSettled() && twisted_dx::settled(); }
} // namespace project_engines
#endif
