// Twisted (TWP-F02 / TWP-F03): CRAFTY patch facts for the offline library tools, from the firmware's own code
// (core/synth/crafty and core/synth/engines/CraftyPatchModel.h). Not part of the firmware.
//   patch_tool info                      the parameters as JSON: id, name, kind, cc, default, choice values
//   patch_tool factory <out.bin>         the 64 factory presets as cr_patch_t records
//   patch_tool reach <patches.bin> <base slot 0..63>
//                                        per patch: can a Tracker part hold it exactly as PRESET <base> plus knobs
//                                        (CraftyPatchModel::knobsFor), the round trip checked byte for byte
//   patch_tool table                     every value of every parameter as the screen shows it (JSON)
//   patch_tool dump <patches.bin> <index>   one patch's values, raw and as the screen shows them
//   patch_tool knobs <patches.bin> <base slot>
//                                        per patch, one line: the Tracker parameter values (id=value, id 0 = PRESET) that
//                                        give it on that base, as tools/perf/dsp/render_engine takes them
#include "CraftyPatchModel.h"

extern "C" {
#include "cr_inst.h"
#include "cr_text.h"
}

#include <cstdio>
#include <cstring>
#include <vector>

using namespace polysynth::crafty_model;

static int info()
{
    printf("{\"np\": %d, \"params\": [\n", CR_NP);
    for (int id = 0; id < CR_NP; id++)
    {
        const int n = choiceCount(id);
        printf("  {\"id\": %d, \"name\": \"%s\", \"page\": \"%s\", \"kind\": %d, \"cc\": %d, \"def\": %d, \"choices\": [", id,
               CR_P[id].name, cr_param_page(static_cast<uint32_t>(id)), CR_P[id].kind, CR_P[id].cc, CR_P[id].def);
        for (int i = 0; i < n; i++)
            printf("%s%d", i ? ", " : "", choiceValue(id, i));
        printf("], \"labels\": [");
        for (int i = 0; i < n; i++)
        {
            cr_patch_t t;
            cr_patch_init(&t, "L");
            t.p[id] = static_cast<uint8_t>(choiceValue(id, i));
            char b[32] = {};
            cr_param_text(&t, static_cast<uint32_t>(id), b, 1, nullptr, nullptr);
            printf("%s\"%s\"", i ? ", " : "", b);
        }
        printf("]}%s\n", id + 1 < CR_NP ? "," : "");
    }
    printf("], \"dest_names\": [");
    for (int d = 0; d < CR_ND; d++)
        printf("%s\"%s\"", d ? ", " : "", CR_DEST_NAME[d]);
    printf("], \"src_names\": [");
    for (int s = 0; s < CR_NSRC; s++)
        printf("%s\"%s\"", s ? ", " : "", CR_SRC_NAME[s]);
    printf("], \"dest_ok\": [");
    for (int s = 0; s < CR_NSRC; s++)
    {
        printf("%s[", s ? ", " : "");
        for (int d = 0; d < CR_ND; d++)
            printf("%s%d", d ? ", " : "", cr_dest_ok(static_cast<uint32_t>(s), static_cast<uint32_t>(d)));
        printf("]");
    }
    printf("]}\n");
    return 0;
}

static int factory(const char* out)
{
    FILE* f = fopen(out, "wb");
    if (!f)
        return 1;
    for (uint32_t s = 0; s < CR_NFACTORY; s++)
    {
        cr_patch_t p;
        (void)cr_preset_get(nullptr, s, &p);
        fwrite(&p, sizeof p, 1, f);
    }
    fclose(f);
    return 0;
}

static std::vector<cr_patch_t> load(const char* path)
{
    std::vector<cr_patch_t> v;
    FILE* f = fopen(path, "rb");
    if (!f)
        return v;
    cr_patch_t p;
    while (fread(&p, sizeof p, 1, f) == 1)
        v.push_back(p);
    fclose(f);
    return v;
}

static int reach(const char* path, int base)
{
    cr_patch_t b;
    (void)cr_preset_get(nullptr, static_cast<uint32_t>(base), &b);
    const auto v = load(path);
    int exact = 0;
    for (size_t i = 0; i < v.size(); i++)
    {
        float knob[CR_NP];
        bool pattern = false;
        const int missed = knobsFor(b, v[i], knob, &pattern);
        cr_patch_t e;
        effectivePatch(b, knob, e);
        int bad = 0;
        for (int id = 0; id < CR_NP; id++)
            bad += e.p[id] != v[i].p[id];
        char name[13] = {};
        memcpy(name, v[i].name, 12);
        printf("%zu \"%s\": %s", i, name, (missed == 0 && bad == 0 && !pattern) ? "exact" : "NOT exact");
        if (missed)
        {
            printf(" | unreachable:");
            for (int id = 0; id < CR_NP; id++)
            {
                float k;
                if (!knobFor(id, b.p[id], v[i].p[id], k))
                    printf(" %s=%d", CR_P[id].name, v[i].p[id]);
            }
        }
        if (pattern)
            printf(" | arp-seq pattern differs from the base's");
        printf("\n");
        exact += missed == 0 && bad == 0 && !pattern;
    }
    printf("exact: %d of %zu on base %d\n", exact, v.size(), base);
    return 0;
}

static int dump(const char* path, int index)
{
    const auto v = load(path);
    if (index < 0 || static_cast<size_t>(index) >= v.size())
        return 1;
    cr_patch_t p = v[static_cast<size_t>(index)];
    char name[13] = {};
    memcpy(name, p.name, 12);
    printf("\"%s\" steps %u pad %u\n", name, p.steps, p.pad);
    for (int id = 0; id < CR_NP; id++)
    {
        char b[32] = {};
        cr_param_text(&p, static_cast<uint32_t>(id), b, 1, nullptr, nullptr);
        printf("  %2d %-9s %-7s %3d  %s\n", id, CR_P[id].name, cr_param_page(static_cast<uint32_t>(id)), p.p[id], b);
    }
    return 0;
}

static int table()
{
    // every value of every parameter as the screen shows it (on INIT): one JSON list per parameter
    printf("[\n");
    for (int id = 0; id < CR_NP; id++)
    {
        printf("  [");
        for (int v = 0; v < 128; v++)
        {
            cr_patch_t t;
            cr_patch_init(&t, "T");
            t.p[id] = static_cast<uint8_t>(v);
            char b[32] = {};
            cr_param_text(&t, static_cast<uint32_t>(id), b, 1, nullptr, nullptr);
            printf("%s\"%s\"", v ? ", " : "", b);
        }
        printf("]%s\n", id + 1 < CR_NP ? "," : "");
    }
    printf("]\n");
    return 0;
}

static int knobs(const char* path, int base)
{
    cr_patch_t b;
    (void)cr_preset_get(nullptr, static_cast<uint32_t>(base), &b);
    for (const auto& p : load(path))
    {
        float knob[CR_NP];
        (void)knobsFor(b, p, knob);
        printf("0=%d", base);
        for (int id = 0; id < CR_NP; id++)
            if (knob[id] != 0.0f)
                printf(" %d=%g", id + 1, static_cast<double>(knob[id]));
        printf("\n");
    }
    return 0;
}

int main(int argc, char** argv)
{
    if (argc >= 2 && !strcmp(argv[1], "info"))
        return info();
    if (argc >= 3 && !strcmp(argv[1], "factory"))
        return factory(argv[2]);
    if (argc >= 4 && !strcmp(argv[1], "reach"))
        return reach(argv[2], atoi(argv[3]));
    if (argc >= 2 && !strcmp(argv[1], "table"))
        return table();
    if (argc >= 4 && !strcmp(argv[1], "dump"))
        return dump(argv[2], atoi(argv[3]));
    if (argc >= 4 && !strcmp(argv[1], "knobs"))
        return knobs(argv[2], atoi(argv[3]));
    fprintf(stderr, "usage: patch_tool info | factory out.bin | reach patches.bin base | knobs patches.bin base\n");
    return 2;
}
