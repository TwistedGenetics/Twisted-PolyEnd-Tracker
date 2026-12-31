#!/usr/bin/env python3
"""Twisted (TG-014): makes 8,000 breaks, reads their features with breakDrums.h and prints kDrumIn and kDrumOut. Not part of the
build: run it when the features change, then paste the two tables into breakDrums.h and run test_break_drums.cpp."""
import os, subprocess, tempfile
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GEN = r"""#include "breakDrums.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
using namespace breaklab;
static double u(double a,double b){return a+(b-a)*rand()/RAND_MAX;}
struct Voice{double f0,f1,sweep,dec,n1,n2,nd,hp,amp;};
// c: K S H g ; adds into x at p
struct KitS{double kf,kd,kclick,sf,sd,sn,snd,slp,hd,hhp,hl,open;};
static void hit(std::vector<double>&x,size_t p,char c,const KitS&k,double g){
  double ph=0,ph2=0,lp=0,lp2=0,h1=0,h2=0; size_t n=std::min<size_t>(x.size()-p,20000);
  for(size_t i=0;i<n;i++){double t=i/44100.,w=u(-1,1),v=0,at=std::min(1.0,i/20.);
   if(c=='K'){ph+=2*M_PI*(k.kf+k.kf*3*exp(-t/0.012))/44100;lp+=.2*(w-lp);v=.9*sin(ph)*exp(-t/k.kd)+k.kclick*lp*exp(-t/.006);}
   else if(c=='S'){ph+=2*M_PI*k.sf*(1+.4*exp(-t/.01))/44100;ph2+=2*M_PI*k.sf*1.8/44100;lp+=k.slp*(w-lp);v=(.5*sin(ph)+.25*sin(ph2))*exp(-t/k.sd)+k.sn*lp*exp(-t/k.snd);}
   else{h1+=k.hhp*(w-h1);double a=w-h1;h2+=k.hhp*(a-h2);v=k.hl*(a-h2)*exp(-t/(c=='O'?k.open:k.hd));}
   x[p+i]+=g*at*v;}
}

int main(int argc,char**argv){ int seed0=atoi(argv[1]),B=atoi(argv[2]); for(int b=0;b<B;b++){ srand(seed0+b);
 double pitch=u(0,1)<.4?u(1,1.45):1;
 KitS k{u(40,95)*pitch,u(.04,.25),u(.05,.8),u(150,290)*pitch,u(.02,.12),u(.4,1.5),u(.04,.22),u(.2,.8),u(.01,.07),u(.08,.6),u(.1,1),u(.08,.3)};
 std::string pat; int kind=rand()%6; const char* pats[]={"K.K.S..S.SK.S..S","K.H.S.HKHKK.S.H.","KHKHSHHSHSKHSHHS","K.HKS.H.K.HKS.HS"}; if(kind<4)pat=pats[kind]; else for(int i=0;i<16;i++)pat+=i%8==0?'K':i%8==4?'S':"KSHH.O.."[rand()%8]; if(u(0,1)<.2){int less=1+rand()%6; for(char&c:pat){int t=c=='K'?1:c=='S'?2:c=='.'?0:4; if(t&less)c=less&4||(less&3)==3&&0?'.':'H';} if(pat.find_first_not_of('.')==std::string::npos)pat="H.H.H.H.H.H.H.H.";}
 bool dry=u(0,1)<.3; if(dry){k.kd=u(.02,.1);} double st=44100*15/u(100,185); int N=u(0,1)<.15?1+rand()%4:32; int off=N<32?rand()%8:0; std::vector<double> x((size_t)(st*N)+400,0); std::vector<size_t> pos; std::string truth; double over=dry?0:u(0,1),room=dry?0:u(0,.35);
 for(int i=0;i<N;i++){char c=pat[(i+off)%16]; size_t p=(size_t)(i*st+(i?u(0,250):0)); bool hat=u(0,1)<over; if(c=='.'){ if((hat&&u(0,1)<.5)||N<3)c='H'; else continue;} double g=c=='S'&&i%4==3?u(.15,.6):u(.6,1); hit(x,p,c,k,g); if(c!='H'&&c!='O'&&hat)hit(x,p,u(0,1)<.2?'O':'H',k,u(.4,1.1)); pos.push_back(p>60&&i?p-(rand()%60):p); truth+=c=='O'?'H':c;}
 if(room>.05){std::vector<double> y=x; for(int d:{1301,2203,3407,5003})for(size_t i=d;i<x.size();i++)y[i]+=room*x[i-d]*(d%2?1:-1); x=y;}
 double tilt=dry?0:u(-1,1),l=0,fl=!dry&&u(0,1)<.4?pow(10,u(-4,-2)):0; for(auto&v:x){v+=fl*u(-1,1);l+=.12*(v-l); v=tilt<0? v+tilt*.85*(v-l): v-tilt*.7*l;}
 double m=0; for(double v:x)m=std::max(m,fabs(v)); double drive=u(.5,4),vol=u(3000,32000); bool half=u(0,1)<.25; std::vector<int16_t> s; for(size_t i=0;i<x.size();i+=half?2:1){double v=half&&i+1<x.size()?(x[i]+x[i+1])/2:x[i]; s.push_back((int16_t)(vol*tanh(v/m*drive)/tanh(drive)));}
 if(half)for(auto&p:pos)p/=2; pos.push_back(s.size()); int n=truth.size(); if(n>48)n=48; DrumSound d[48]; float most[4]={}; for(int i=0;i<n;i++){d[i]=hearDrum(s.data()+pos[i],pos[i+1]-pos[i],pos[i],half?22050:44100); for(int q=0;q<4;q++)most[q]=std::max(most[q],d[i].now[q]);}
 if(n<4&&argc<=3)continue; if(argc>3){nameDrums(d,n); for(int i=0;i<n;i++)printf("%d %d %d %d\n",b,truth[i]=='K'?1:truth[i]=='S'?2:3,(int)d[i].kind,n);}
 else for(int i=0;i<n;i++){float f[kDrumFeatures]; drumFeatures(d[i],most,f); printf("%d",truth[i]=='K'?0:truth[i]=='S'?1:2); for(float v:f)printf(" %.4f",v); puts("");} } }
"""
with tempfile.TemporaryDirectory() as d:
    open(d + "/gen.cpp", "w").write(GEN)
    subprocess.check_call(["g++", "-std=gnu++20", "-O2", "-w", "-I" + ROOT + "/core/effector", d + "/gen.cpp", "-o", d + "/gen"])
    subprocess.check_call([d + "/gen", "1000", "8000"], stdout=open(d + "/train.txt", "w"))
    D=np.loadtxt(d + '/train.txt'); y=D[:,0].astype(int); X=D[:,1:]; n=len(y)
    sw=(n/3/np.bincount(y,minlength=3))[y]; T=np.eye(3)[y]; rng=np.random.default_rng(1); H=8
    P=[rng.normal(0,.3,(H,X.shape[1])),rng.normal(0,.3,(3,H+1))]; M=[np.zeros_like(p) for p in P]; V=[np.zeros_like(p) for p in P]
    t=0
    for ep in range(60):
        o=rng.permutation(n); lr=.01*(1 if ep<30 else .3 if ep<48 else .1)
        for s in range(0,n,512):
            i=o[s:s+512]; x=X[i]; h=np.tanh(x@P[0].T); hb=np.c_[h,np.ones(len(i))]; z=hb@P[1].T; z-=z.max(1,keepdims=True); q=np.exp(z); q/=q.sum(1,keepdims=True)
            d=(q-T[i])*sw[i][:,None]/len(i); g1=d.T@hb+1e-4*P[1]; g0=((d@P[1][:,:H])*(1-h*h)).T@x+1e-4*P[0]; t+=1
            for k,g in enumerate((g0,g1)):
                M[k]=.9*M[k]+.1*g; V[k]=.999*V[k]+.001*g*g; P[k]-=lr*M[k]/(1-.9**t)/(np.sqrt(V[k]/(1-.999**t))+1e-8)
    h=np.tanh(X@P[0].T); print('train',(np.argmax(np.c_[h,np.ones(n)]@P[1].T,1)==y).mean())
    tab=lambda W:''.join('    { '+', '.join('%.2ff'%q for q in r)+' },\n' for r in W)
    w='// Fitted to 8,000 made-up breaks: hats over the drums, tails, rooms, noise, dull, thin, overdriven, dry, half the rate\nconstexpr float kDrumIn[kDrumUnits][kDrumFeatures] = {\n'+tab(P[0])+'};\nconstexpr float kDrumOut[3][kDrumUnits + 1] = {\n'+tab(P[1])+'};'

    print(w)
