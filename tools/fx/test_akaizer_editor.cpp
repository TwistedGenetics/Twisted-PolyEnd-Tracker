// Twisted: the Sample Editor's Akaizer through the editor's own steps (mtEffect.cpp: load, process, apply), built by
// test_akaizer_editor.py.   L R outL outR stretch cycle freq semitones tune streamed(0/1) instrumentIsStereo(0/1) from to
#include "editor_stub.h"
#include "mtEffectAkaizer.h"
#include <cstdlib>
static std::vector<int16_t> rd(const char* p) { std::vector<int16_t> v; FILE* f = fopen(p, "rb"); int16_t b[4096]; size_t n; while ((n = fread(b, 2, 4096, f)) > 0) v.insert(v.end(), b, b + n); fclose(f); return v; }
static void wr(const char* p, const int16_t* x, uint32_t n) { FILE* f = fopen(p, "wb"); fwrite(x, 2, n, f); fclose(f); }
int main(int, char** a)
{
    auto l = rd(a[1]), r = rd(a[2]);
    auto& m = mtProject.sampleMemory[0];
    mtProject.instrument[0].isActive = 1; mtProject.instrument[0].sample.length = l.size(); mtProject.instrument[0].tuneResample = atoi(a[9]);
    m.address[0] = l.data(); m.address[1] = r.data(); m.isStreamed = atoi(a[10]); m.isStereo = atoi(a[11]);
    newFileManager.stereo = atoi(a[11]);
    mtEffectAkaizer& fx = sampleEditorAkaizer;
    fx.setBaseSampleLength(l.size()); fx.clearLoadedData();
    float v[] = { (float)atof(a[5]), (float)atof(a[6]), (float)atof(a[7]), (float)atof(a[8]) };
    for (int i = 0; i < 4; i++) fx.setParameter(v[i], i);
    if (fx.startLoad(0) != mtEffect::loadingSuccessful) return 3;
    while (fx.getLoadingState()) fx.update();
    fx.changeSelectionRange(atoi(a[12]), atoi(a[13]));
    if (!fx.processSelection()) return 4;
    int steps = 0, most = 0;
    while (fx.getProcessingSelectionState()) { fx.update(); most = std::max<int>(most, fx.getProcessingSelectionProgress()); if (++steps > 5000000) return 5; }
    if (most > 101 && atoi(a[12]) == 0 && atoi(a[13]) == 65535) return 6; // progress never runs past the end (the editor adds what is not selected, for every effect)
    fx.apply();
    const uint32_t n = fx.getLengthToPolyphonicPlay();
    wr(a[3], fx.getAddresToPolyphonicPlay(mtEffect::kLeft), n); wr(a[4], fx.getAddresToPolyphonicPlay(mtEffect::kRight), n);
    if (rd(a[1]) != l || rd(a[2]) != r) return 7; // the instrument's own sample
    return 0;
}
