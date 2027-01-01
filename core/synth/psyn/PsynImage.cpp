#include "PsynImage.h"
#include "PluginFence.h"

#include <cstring>
#include <initializer_list>
#include <new>

namespace twpsyn
{
static constexpr uint32_t kMagic = 0x54575053u;

const char* message(Result r)
{
    switch (r)
    {
        case Result::kOk: return "Plugin loaded";
        case Result::kReadError: return "Can't read the plugin";
        case Result::kNotAPlugin: return "Not a synth plugin";
        case Result::kDamaged: return "Damaged plugin file";
        case Result::kNoMemory: return "Not enough sample memory";
        case Result::kRefused: return "Plugin did not start";
    }
    return "";
}

void Arena::init(void* base, uint32_t bytes)
{
    head = nullptr;
    total = taken = most = furthest = failures = 0;
    const uintptr_t from = (reinterpret_cast<uintptr_t>(base) + 31u) & ~(uintptr_t)31u;
    const uint32_t skipped = (uint32_t)(from - reinterpret_cast<uintptr_t>(base));
    if (base == nullptr || bytes < skipped + 2u * kBlockHeader)
        return;
    total = (bytes - skipped) & ~31u;
    head = new (reinterpret_cast<void*>(from)) Block{ total - kBlockHeader, 0, nullptr, nullptr, kMagic };
}

void* Arena::alloc(uint32_t bytes)
{
    if (bytes == 0 || bytes > total)
    {
        failures += bytes != 0;
        return nullptr;
    }
    bytes = (bytes + 31u) & ~31u;
    for (Block* b = head; b != nullptr; b = b->next)
    {
        if (b->used || b->bytes < bytes)
            continue;
        if (b->bytes >= bytes + kBlockHeader + 32u)
        {
            uint8_t* rest = reinterpret_cast<uint8_t*>(b + 1) + bytes;
            Block* r = new (rest) Block{ b->bytes - bytes - kBlockHeader, 0, b->next, b, kMagic };
            if (r->next != nullptr)
                r->next->prev = r;
            b->next = r;
            b->bytes = bytes;
        }
        b->used = 1;
        taken += b->bytes + kBlockHeader;
        most = taken > most ? taken : most;
        const uint32_t end = (uint32_t)(reinterpret_cast<uint8_t*>(b + 1) - reinterpret_cast<uint8_t*>(head)) + b->bytes;
        furthest = end > furthest ? end : furthest;
        memset(b + 1, 0, b->bytes);
        return b + 1;
    }
    failures++;
    return nullptr;
}

void Arena::free(void* p)
{
    if (p == nullptr || head == nullptr)
        return;
    const uintptr_t at = reinterpret_cast<uintptr_t>(p), from = reinterpret_cast<uintptr_t>(head);
    if ((at & 31u) != 0 || at < from + kBlockHeader || at >= from + total)
        return; // not ours
    Block* b = static_cast<Block*>(p) - 1;
    if (b->magic != kMagic || !b->used)
        return;
    b->used = 0;
    taken -= b->bytes + kBlockHeader;
    auto join = [](Block* a) // with the free block after it
    {
        Block* n = a->next;
        if (n == nullptr || n->used)
            return;
        a->bytes += n->bytes + kBlockHeader;
        a->next = n->next;
        if (a->next != nullptr)
            a->next->prev = a;
        n->magic = 0;
    };
    join(b);
    if (b->prev != nullptr && !b->prev->used)
        join(b->prev);
}

uint32_t Arena::largestFree() const
{
    uint32_t best = 0;
    for (const Block* b = head; b != nullptr; b = b->next)
        if (!b->used && b->bytes > best)
            best = b->bytes;
    return best;
}

static uint32_t loadedBytes(const PsynHeader& h) { return h.code_size + h.rodata_size + h.data_size; }
uint32_t imageBytes(const PsynHeader& h) { return loadedBytes(h) + h.bss_size; }

Result readHeader(const Source& source, PsynHeader& h)
{
    if (source.fileBytes <= sizeof(h))
        return Result::kNotAPlugin;
    if (source.read(source.context, &h, sizeof(h)) != (int32_t)sizeof(h))
        return Result::kReadError;
    if (h.magic != PSYN_MAGIC || h.api_version != PSYN_API_VERSION)
        return Result::kNotAPlugin;
    for (uint32_t part : { h.code_size, h.rodata_size, h.data_size, h.bss_size })
        if (part > kMaxImage || (part & 7u) != 0)
            return Result::kDamaged;
    const uint32_t loaded = loadedBytes(h);
    const bool fits = h.code_size > 0 && imageBytes(h) <= kMaxImage && h.reloc_count <= kMaxImage / 4u &&
                      source.fileBytes == sizeof(h) + loaded + h.reloc_count * 4u && (h.entry_offset & ~1u) < h.code_size &&
                      h.init_array_count <= 1024u && (h.init_array_offset & 3u) == 0 && h.init_array_offset <= loaded &&
                      h.init_array_count * 4u <= loaded - h.init_array_offset && h.max_voices >= 1 && h.max_voices <= 8;
    return fits ? Result::kOk : Result::kDamaged;
}

static void setHalves(uint8_t* at, uint16_t value) // the 16 bits of a Thumb-2 MOVW or MOVT
{
    uint16_t a, b;
    memcpy(&a, at, 2);
    memcpy(&b, at + 2, 2);
    a = (uint16_t)((a & ~0x040Fu) | (((value >> 11) & 1u) << 10) | ((value >> 12) & 0xFu));
    b = (uint16_t)((b & ~0x70FFu) | (((value >> 8) & 7u) << 12) | (value & 0xFFu));
    memcpy(at, &a, 2);
    memcpy(at + 2, &b, 2);
}

static Result relocate(const Source& source, const PsynHeader& h, uint8_t* image)
{
    const uint32_t loaded = loadedBytes(h), base = (uint32_t)reinterpret_cast<uintptr_t>(image);
    uint32_t words[64], left = h.reloc_count, have = 0, at = 0;
    auto next = [&](uint32_t& w)
    {
        if (at == have)
        {
            have = left < 64u ? left : 64u;
            at = 0;
            if (have == 0 || source.read(source.context, words, have * 4u) != (int32_t)(have * 4u))
                return false;
            left -= have;
        }
        w = words[at++];
        return true;
    };
    while (left > 0 || at < have)
    {
        uint32_t w, target;
        if (!next(w))
            return Result::kReadError;
        const uint32_t kind = w >> 30, offset = w & 0x3FFFFFFFu;
        if (offset + 4u > loaded || kind == 3u)
            return Result::kDamaged;
        if (kind == 0)
        {
            memcpy(&target, image + offset, 4);
            if ((target & ~1u) > imageBytes(h))
                return Result::kDamaged;
            target += base;
            memcpy(image + offset, &target, 4);
            continue;
        }
        if (left == 0 && at == have)
            return Result::kDamaged;
        if (!next(target))
            return Result::kReadError;
        if ((target & ~1u) > imageBytes(h))
            return Result::kDamaged;
        target += base;
        setHalves(image + offset, (uint16_t)(kind == 1u ? target : target >> 16));
    }
    return Result::kOk;
}

static void codeIsReady([[maybe_unused]] uint8_t* image, [[maybe_unused]] uint32_t bytes)
{
#if defined(__arm__)
    // clean the data cache and drop the instruction cache, or the processor runs what lay here before
    __asm volatile("dsb\n isb" ::: "memory");
    for (uintptr_t p = reinterpret_cast<uintptr_t>(image) & ~(uintptr_t)31u; p < reinterpret_cast<uintptr_t>(image) + bytes; p += 32)
        *reinterpret_cast<volatile uint32_t*>(0xE000EF70u) = (uint32_t)p; // SCB->DCCIMVAC
    __asm volatile("dsb" ::: "memory");
    *reinterpret_cast<volatile uint32_t*>(0xE000EF50u) = 0u; // SCB->ICIALLU
    __asm volatile("dsb\n isb" ::: "memory");
#endif
}

Result load(const Source& source, const PsynHeader& h, Arena& arena, const PsynHostApi& host, Plugin& plugin, const Inside* inside)
{
    plugin = {};
    const uint32_t loaded = loadedBytes(h);
    uint8_t* image = static_cast<uint8_t*>(arena.alloc(imageBytes(h))); // zeroed: so are the plugin's variables
    if (image == nullptr)
        return Result::kNoMemory;
    Result r = source.read(source.context, image, loaded) == (int32_t)loaded ? relocate(source, h, image) : Result::kReadError;
    if (r == Result::kOk)
    {
        const uint32_t base = (uint32_t)reinterpret_cast<uintptr_t>(image);
        for (uint32_t i = 0; i < h.init_array_count; i++)
        {
            uint32_t f;
            memcpy(&f, image + h.init_array_offset + i * 4u, 4);
            if (f != 0 && (f & ~1u) - base >= h.code_size)
                r = Result::kDamaged;
        }
    }
#if defined(__arm__) // anywhere else the plugin's code can't run: the tests look at the image
    if (r == Result::kOk)
    {
        codeIsReady(image, imageBytes(h));
        struct Entry
        {
            PsynEntryFn start;
            const PsynHostApi* host;
            const PsynPluginApi** api;
        };
        const Entry entry{ reinterpret_cast<PsynEntryFn>(reinterpret_cast<uintptr_t>(image + h.entry_offset) | 1u), &host, &plugin.api };
        const auto start = [](void* p)
        {
            const Entry& e = *static_cast<const Entry*>(p);
            const PsynPluginApi* const api = e.start(e.host);
            fenceOpen(); // what follows is ours
            *e.api = api;
        };
        if (inside == nullptr)
            start(const_cast<Entry*>(&entry));
        else if (!inside->call(inside->context, start, const_cast<Entry*>(&entry)))
            r = Result::kRefused;
        if (plugin.api == nullptr || plugin.api->create_metadata == nullptr || plugin.api->create_voice == nullptr ||
            plugin.api->destroy_voice == nullptr || plugin.api->voice_render_audio == nullptr)
            r = Result::kRefused;
        for (uint32_t i = 0; r == Result::kOk && i < h.init_array_count; i++)
        {
            uint32_t f;
            memcpy(&f, image + h.init_array_offset + i * 4u, 4);
            if (f == 0)
                continue;
            const auto one = [](void* p) { reinterpret_cast<void (*)()>(p)(); };
            if (inside == nullptr)
                one(reinterpret_cast<void*>(f | 1u));
            else if (!inside->call(inside->context, one, reinterpret_cast<void*>(f | 1u)))
                r = Result::kRefused;
        }
    }
#else
    (void)host;
    (void)inside;
    (void)codeIsReady;
#endif
    if (r != Result::kOk)
    {
        plugin.api = nullptr;
        arena.free(image);
        return r;
    }
    plugin.header = h;
    plugin.image = image;
    return Result::kOk;
}

void unload(Plugin& plugin, Arena& arena)
{
    arena.free(plugin.image);
    plugin = {};
}
} // namespace twpsyn
