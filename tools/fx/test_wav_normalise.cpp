// Twisted: TG-065 on a computer: core/effector/wavNormalise.h against made-up files on a made-up card.
#include "../../core/effector/wavNormalise.h"
#include <map>
#include <string>
#include <vector>
typedef std::string B;
static int failed = 0;
#define CHECK(w, c) do { const bool ok_ = (c); if (!ok_) failed++; printf("%s  %s\n", ok_ ? "ok  " : "FAIL", w); } while (0)
struct Card {
    enum Mode { kRead, kWriteCreateNew };
    struct F { B name; size_t at; bool write; };
    typedef F* FileHandle;
    std::map<B, B> f; int open = 0; long writesLeft = 1L << 40;
    bool exists(const char* p) { return f.count(p); }
    bool remove(const char* p) { return f.erase(p); }
    bool rename(const char* a, const char* b) { if (!f.count(a) || f.count(b)) return false; f[b] = f[a]; f.erase(a); return true; }
    std::tuple<bool, F*> openFile(const char* p, Mode m) { if (m == kRead ? !f.count(p) : f.count(p)) return { false, nullptr }; if (m != kRead) f[p] = ""; open++; return { true, new F{ p, 0, m != kRead } }; }
    size_t getFileSize(F* h) { return f[h->name].size(); }
    int32_t readFile(void* d, size_t n, F* h) { const B& b = f[h->name]; n = std::min(n, b.size() - std::min(b.size(), h->at)); memcpy(d, b.data() + h->at, n); h->at += n; return n; }
    int32_t writeFile(const void* d, size_t n, F* h) { if ((writesLeft -= n) < 0) return -1; f[h->name].append((const char*)d, n); return n; }
    bool seekFile(uint32_t p, F* h) { h->at = p; return true; }
    void closeFile(F* h) { open--; delete h; }
};
static void le(B& b, uint32_t v, int n) { for (int i = 0; i < n; i++) b += (char)(v >> (8 * i)); }
static B wav(int bits, bool flt, int ch, const std::vector<double>& x, bool ext = false, bool wrongSize = false) {
    B fmt; le(fmt, ext ? 0xFFFE : flt ? 3 : 1, 2); le(fmt, ch, 2); le(fmt, 44100, 4); le(fmt, 44100 * ch * bits / 8, 4); le(fmt, ch * bits / 8, 2); le(fmt, bits, 2);
    if (ext) { le(fmt, 22, 2); le(fmt, bits, 2); le(fmt, 0, 4); le(fmt, flt ? 3 : 1, 2); fmt.append(14, 'g'); }
    B d; for (double v : x) { if (flt) { float q = v; uint32_t u; memcpy(&u, &q, 4); le(d, u, 4); } else if (bits == 8) le(d, (int)lround(v * 128) + 128, 1); else le(d, (uint32_t)(int64_t)llround(v * pow(2, bits - 1)), bits / 8); }
    B r = "WAVEjunk"; le(r, 3, 4); r += "abc"; r += '\0'; r += "fmt "; le(r, fmt.size(), 4); r += fmt; r += "data"; le(r, wrongSize ? 0xFFFFFFFFu : d.size(), 4); r += d; if (!wrongSize) { if (d.size() & 1) r += '\0'; r += "smpl"; le(r, 8, 4); r += "LOOPDATA"; }
    B o = "RIFF"; le(o, r.size(), 4); return o + r; }
static WavNormaliser<Card>::State go(Card& c, const char* n, int block, float* gain = nullptr) {
    WavNormaliser<Card> w; static std::vector<uint8_t> buf(32640); w.start(&c, n, "out/x.part", "out/x.wav"); while (w.busy()) w.step(buf.data(), block); if (gain) *gain = w.gain(); return w.state(); }
int main() {
    typedef WavNormaliser<Card>::State S; srand(2);
    std::vector<double> x; for (int i = 0; i < 40001; i++) x.push_back(.25 * sin(i * .05) * (i % 7000) / 7000.0);
    double top = 0; for (double v : x) top = std::max(top, fabs(v));
    for (int kind = 0; kind < 6; kind++) for (int block : { 12, 1200, 32640 }) {
        const int bits[] = { 8, 16, 24, 32, 32, 24 }; const bool flt = kind == 4, ext = kind == 5; Card c; const B a = wav(bits[kind], flt, 1, x, ext); c.f["a.wav"] = a; const S s = go(c, "a.wav", block); const B& o = c.f["out/x.wav"];
        const size_t start = a.find("data", 30) + 8, n = x.size() * bits[kind] / 8; bool same = o.size() == a.size() && o.substr(0, start) == a.substr(0, start) && o.substr(start + n) == a.substr(start + n);
        double peak = 0, worst = 0; for (size_t i = 0; i < x.size() && same; i++) { double v; const uint8_t* p = (const uint8_t*)o.data() + start + i * bits[kind] / 8; if (flt) { float q; memcpy(&q, p, 4); v = q; } else if (bits[kind] == 8) v = (p[0] - 128) / 128.0; else { int32_t q = 0; memcpy((char*)&q + 4 - bits[kind] / 8, p, bits[kind] / 8); v = q / 2147483648.0; } peak = std::max(peak, fabs(v)); worst = std::max(worst, fabs(v - x[i] * .96605 / top)); }
        char t[120]; snprintf(t, sizeof t, "%d bit%s%s, blocks of %d: peak %.4f, largest error %.6f, the rest byte for byte", bits[kind], flt ? " float" : "", ext ? " extensible" : "", block, peak, worst);
        CHECK(t, s == S::done && same && fabs(peak - .966) < (kind ? .0002 : .02) && worst < (kind == 0 ? .04 : .0002) && c.f["a.wav"] == a && c.f.size() == 2 && c.open == 0); }
    { Card c; std::vector<double> l(3000, .5); l[7] = -1; const B a = wav(16, false, 2, l); c.f["a.wav"] = a; float g; CHECK("full scale: lowered to -0.3 dB, not clipped", go(c, "a.wav", 1200, &g) == S::done && fabsf(g - .96605f) < 1e-5); }
    { Card c; c.f["a.wav"] = wav(16, false, 1, x, false, true); CHECK("a wrong data size (streamed recording) is read to the end of the file", go(c, "a.wav", 1200) == S::done && c.f["out/x.wav"].size() == c.f["a.wav"].size()); }
    { Card c; c.f["a.wav"] = wav(16, false, 1, std::vector<double>(500, 0)); CHECK("silence: no copy", go(c, "a.wav", 1200) == S::silent && c.f.size() == 1 && c.open == 0); }
    { Card c; c.f["a.wav"] = wav(16, false, 1, x); c.f["out/x.wav"] = "mine"; CHECK("an existing file is never replaced", go(c, "a.wav", 1200) == S::exists && c.f["out/x.wav"] == "mine"); }
    { Card c; c.f["a.wav"] = wav(16, false, 1, x); c.f["a.wav"][c.f["a.wav"].find("fmt ") + 8] = 2; CHECK("compressed: refused", go(c, "a.wav", 1200) == S::unsupported && c.open == 0); }
    { Card c; c.f["a.wav"] = wav(16, false, 1, x); c.writesLeft = 30000; const B a = c.f["a.wav"]; CHECK("card full: no half file, the original unharmed", go(c, "a.wav", 1200) == S::failed && c.f.size() == 1 && c.f["a.wav"] == a && c.open == 0); }
    { bool ok = true; const B good = wav(16, false, 1, std::vector<double>(300, .1)); for (int i = 0; i < 20000; i++) { Card c; B b = good; for (int k = 0; k < 4; k++) b[rand() % b.size()] = (char)rand(); if (rand() % 2) b.resize(rand() % b.size()); c.f["a.wav"] = b; go(c, "a.wav", 1200); ok &= c.open == 0 && c.f["a.wav"] == b; } CHECK("20,000 damaged files: no crash, no endless loop", ok); }
    printf("wav normalise: %d failed\n", failed); return failed != 0;
}
