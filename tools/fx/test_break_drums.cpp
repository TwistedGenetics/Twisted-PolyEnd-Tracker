// Twisted (TG-014, 030): which drum it is, over many made-up drums, and the patterns played with them.
#include "../../core/effector/breakDrums.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>
using namespace breaklab;
static int failed = 0;
#define CHECK(name, cond) do { const bool ok_ = (cond); failed += !ok_; printf("%s  %s\n", ok_ ? "ok  " : "FAIL", name); } while (0)
static double u(double a, double b) { return a + (b - a) * rand() / RAND_MAX; }
static std::vector<double> drum(char c)
{
    std::vector<double> y(9000); const double amp = u(.15, .9); double lp = 0, hp = 0;
    const double f = c == 'K' ? u(42, 75) : u(165, 260), sweep = u(.8, 3), fall = u(300, 900), len = c == 'K' ? u(2500, 7000) : c == 'S' ? u(1500, 4500) : u(300, 3500), noise = c == 'K' ? u(0, .15) : u(.35, .9), tone = u(.25, .7), dull = c == 'S' ? u(.3, .9) : u(.45, .8);
    for (size_t i = 0; i < y.size(); i++) { const double w = u(-1, 1), e = std::min(1.0, i / 10.0) * exp(-(double)i / len); lp += dull * (w - lp); hp += .35 * (w - hp);
        y[i] = amp * e * (c == 'K' ? sin(6.2832 * (f * i / 44100 + sweep * (1 - exp(-(double)i / fall)))) + (i < 300 ? noise * w : 0) : c == 'S' ? tone * sin(6.2832 * f * i / 44100) * exp(-(double)i / 2500) + noise * lp : (w - hp)); }
    return y;
}
// Made up; other than those that the numbers in breakDrums.h were fitted to
struct KitS{double kf,kd,kclick,sf,sd,sn,snd,slp,hd,hhp,hl,open;};
static void hit(std::vector<double>&x,size_t p,char c,const KitS&k,double g){
  double ph=0,ph2=0,lp=0,lp2=0,h1=0,h2=0; size_t n=std::min<size_t>(x.size()-p,20000);
  for(size_t i=0;i<n;i++){double t=i/44100.,w=u(-1,1),v=0,at=std::min(1.0,i/20.);
   if(c=='K'){ph+=2*M_PI*(k.kf+k.kf*3*exp(-t/0.012))/44100;lp+=.2*(w-lp);v=.9*sin(ph)*exp(-t/k.kd)+k.kclick*lp*exp(-t/.006);}
   else if(c=='S'){ph+=2*M_PI*k.sf*(1+.4*exp(-t/.01))/44100;ph2+=2*M_PI*k.sf*1.8/44100;lp+=k.slp*(w-lp);v=(.5*sin(ph)+.25*sin(ph2))*exp(-t/k.sd)+k.sn*lp*exp(-t/k.snd);}
   else{h1+=k.hhp*(w-h1);double a=w-h1;h2+=k.hhp*(a-h2);v=k.hl*(a-h2)*exp(-t/(c=='O'?k.open:k.hd));}
   x[p+i]+=g*at*v;}
}
static void wholeBreaks()
{
  int conf[4][4]={},whole=0; const char*names="OKSH"; const int B=400; 
  for(int b=0;b<B;b++){ srand(b+1);
   KitS k{u(45,85),u(.05,.18),u(.05,.5),u(160,260),u(.03,.09),u(.5,1.3),u(.05,.16),u(.25,.7),u(.015,.05),u(.15,.4),u(.15,.5),u(.1,.25)};
   const char* pats[]={"K.K.S..S.SK.S..S","K.H.S.HKHKK.S.H.","KHKHSHHSHSKHSHHS","K.HKS.H.K.HKS.HS"}; std::string pat=pats[rand()%4]; double st=44100*15/u(130,180); int N=32;
   std::vector<double> x((size_t)(st*N)+10,0); std::vector<size_t> pos; std::string truth; double over=u(0,1),room=u(0,.25);
   for(int i=0;i<N;i++){char c=pat[i%16]; size_t p=(size_t)(i*st); bool hat=u(0,1)<over; if(c=='.'){ if(hat&&u(0,1)<.5)c='H'; else continue;} double g=c=='S'&&i%4==3?u(.2,.5):u(.7,1); hit(x,p,c,k,g); if(c!='H'&&hat)hit(x,p,'H',k,u(.4,1)); pos.push_back(p); truth+=c;}
   if(room>.05){std::vector<double> y=x; for(int d:{1301,2203,3407,5003})for(size_t i=d;i<x.size();i++)y[i]+=room*x[i-d]*(d%2?1:-1); x=y;}
   double tilt=u(-1,1),l=0; for(auto&v:x){l+=.12*(v-l); v=tilt<0? v+tilt*.8*(v-l): v-tilt*.6*l;}   // dull or thin
   double m=0; for(double v:x)m=std::max(m,fabs(v)); double drive=u(1,3); std::vector<int16_t> s; for(double v:x)s.push_back((int16_t)(30000*tanh(v/m*drive)/tanh(drive)));
   pos.push_back(s.size()); int n=truth.size(); int out[64]; DrumSound dd[64]; for(int i=0;i<n;i++) dd[i]=hearDrum(s.data()+pos[i],pos[i+1]-pos[i],pos[i],44100); nameDrums(dd,n); for(int i=0;i<n;i++) out[i]=(int)dd[i].kind; int bad=0; for(int i=0;i<n;i++){int t=truth[i]=='K'?1:truth[i]=='S'?2:3; conf[t][out[i]]++; bad+=t!=out[i];} whole+=bad==0; }
  int all=0,ok=0; for(int t=1;t<4;t++){printf("%c:",names[t]); for(int o=0;o<4;o++){printf(" %c %d",names[o],conf[t][o]);all+=conf[t][o];ok+=t==o?conf[t][o]:0;} puts("");} printf("      %.1f %% right, %d of %d breaks without a mistake\n",100.*ok/all,whole,B); CHECK("drums: whole breaks with tails, hats over the drums, room, dull or thin, overdriven: 97 of 100 are heard right", ok > 0.97 * all);
}

int main()
{
    wholeBreaks();
    srand(11); const char* names = "KSH"; const Drum want[3] = { Drum::kick, Drum::snare, Drum::hat };
    for (int layer = 0; layer < 2; layer++) for (double rate : { 44100., 22050. }) { int wrong[3] = {}; const int each = 400;
        for (int k = 0; k < 3; k++) for (int n = 0; n < each; n++) { auto y = drum(names[k]); if (layer && k < 2) { auto h = drum('H'); double a = 0, b = 0; for (size_t i = 0; i < 2600; i++) { a += y[i] * y[i]; b += h[i] * h[i]; } const double g = .5 * sqrt(a / b); for (size_t i = 0; i < y.size(); i++) y[i] += h[i] * g; }
            std::vector<int16_t> x; for (size_t i = 0; i < y.size(); i += rate < 30000 ? 2 : 1) x.push_back((int16_t)std::max(-32767., std::min(32767., 32767 * (rate < 30000 && i + 1 < y.size() ? (y[i] + y[i + 1]) / 2 : y[i])))); wrong[k] += listenToDrum(x.data(), x.size(), (float)rate).kind != want[k]; }
        printf("      %s, %.0f Hz: wrong of %d: %d kicks, %d snares, %d hats\n", layer ? "a hat over kicks and snares" : "single drums", rate, each, wrong[0], wrong[1], wrong[2]); CHECK("drums: at least 19 of 20 are heard right", std::max(wrong[0], std::max(wrong[1], wrong[2])) <= each / 20); }
    std::vector<int16_t> none(5000); CHECK("drums: silence is no drum, a scrap neither", listenToDrum(none.data(), 5000, 44100).kind == Drum::other && listenToDrum(none.data(), 0, 44100).kind == Drum::other && listenToDrum(none.data(), 100, 44100).kind == Drum::other);
    bool form = true; std::set<std::string> all; for (auto& t : kTemplates) { form &= strlen(t.steps) == 32 && strspn(t.steps, "KSHg.") == 32 && t.steps[0] == 'K' && strlen(t.name) < 12; all.insert(t.steps); } CHECK("beats: two bars each, begin with a kick, all different", form && all.size() == kTemplateCount);
    bool ok = true, quiet = true, varied = true; for (int n = 0; n < 500; n++) { DrumSound d[kMaxSlices]; const int slices = 1 + rand() % 48; for (int i = 0; i < slices; i++) d[i] = { (Drum)(rand() % 4), (float)u(.01, .5) }; Kit k; k.make(d, slices); float top = 0; for (int i = 0; i < slices; i++) if (d[i].kind == Drum::snare) top = std::max(top, d[i].level);
        for (int w = 0; w < kTemplateCount; w++) for (uint32_t take = 0; take < 4; take++) for (int s = 0; s < 130; s++) { const char c = templateStep(w, s, take); const TemplateNote a = templateNote(k, w, s, take); if (c == '.') { ok &= a.slice < 0; continue; } const int have = c == 'K' ? k.count[0] : c == 'H' ? k.count[2] : c == 'S' ? k.count[1] : k.count[1] + k.count[3]; ok &= (a.slice >= 0) == (have > 0) && a.slice < slices; if (a.slice < 0) continue; const DrumSound& x = d[a.slice]; ok &= x.kind == (c == 'K' ? Drum::kick : c == 'H' ? Drum::hat : Drum::snare); if (c == 'S') quiet &= x.level > .5f * top && a.volume < 0; if (c == 'g') quiet &= k.count[3] ? x.level <= .5f * top && a.volume < 0 : a.volume == 30; } }
    CHECK("beats: every step gets its drum, or nothing when the break has none", ok); CHECK("beats: loud snares on the beat, ghosts are quiet ones", quiet);
    { DrumSound d[8]; for (int i = 0; i < 8; i++) d[i] = { i < 4 ? Drum::kick : Drum::snare, .5f }; Kit k; k.make(d, 8); int used[8] = {}; for (uint32_t t = 1; t < 200; t++) for (int s = 0; s < 32; s++) { const auto a = templateNote(k, 1, s, t); if (a.slice >= 0) used[a.slice]++; } int lo = 1 << 30, hi = 0; for (int i = 0; i < 4; i++) { lo = std::min(lo, used[i]); hi = std::max(hi, used[i]); } varied &= lo > hi * 3 / 4; CHECK("beats: over many takes every slice has its turn", varied); }
    { bool fills = true; for (int w = 0; w < kTemplateCount; w++) for (int st = 0; st < 128; st++) { fills &= templateStep(w, st, 0) == kTemplates[w].steps[st % 32] && templateStep(w, st, 2) == templateStep(w, st, 0); if (st % 64 < 56) fills &= templateStep(w, st, 1) == templateStep(w, st, 0); else fills &= templateStep(w, st, 1) == kTemplates[7].steps[st % 32]; } CHECK("beats: every second take ends four bars with a fill, the rest stays", fills); }
    printf("break drums: %d failed\n", failed); return failed != 0;
}
