import math, random
from show import *
from figs import *
P={}
def pic(n):
    def d(f): P[n]=f; return f
    return d
def cell(x,y,w,s,hi=False,size=18,fill=None,col=INK):
    return rect(x,y,w,36,fill or (ACCENT_BG if hi else "#fff"),ACCENT if hi else RULE,2 if hi else 1.2,4)+text(x+w/2,y+25,s,size,"bold",col,"middle")
def flow(y,labels,x0=0,w=None,gap=34,h=74,hi=()):
    n=len(labels); w=w or (W-gap*(n-1))/n; o=""
    for i,l in enumerate(labels):
        x=x0+i*(w+gap); l=l if isinstance(l,tuple) else (l,)
        o+=rect(x,y,w,h,ACCENT_BG if i in hi else "#fff",ACCENT if i in hi else INK,3 if i in hi else 2,8)
        for k,s in enumerate(l): o+=text(x+w/2,y+h/2+7+(k-(len(l)-1)/2)*24,s,18,"bold" if k==0 else "normal",INK,"middle")
        if i<n-1: o+=arrow(x+w+4,y+h/2,x+w+gap-3,y+h/2)
    return o
pic(1)(fig_keys)
@pic(2)
def _():
    rows=[(0,"SD card","","dir"),(1,"Firmware","the .ptf update file","dir"),(1,"Effects","Sample Editor effects (.ptfx) and Presets","dir"),(1,"Impulse Responses","53 reverb spaces","dir"),(1,"Crafty","","dir"),(2,"Banks/Library","the 2,048 presets","dir"),(2,"Banks/User","My Presets: back this up","dir"),(2,"Wavetables","your own WAV wavetables","dir"),(2,"TableIndex.txt","never delete this file","file"),(1,"DX7","DX7 banks (.syx)","dir"),(1,"Grooves","grooves you have taken","dir"),(1,"Projects","your songs","dir")]
    return svg(W,390,folder_tree(10,32,rows,19,31).replace(f'x="{10+400}"','x="410"'),"SD card folders")
@pic(3)
def _():
    o=text(0,24,"1. Hold Shift and switch on",19,"bold"); k,w=key(0,46,"Shift",110,True); o+=k
    o+=arrow(130,66,250,66)+'<g transform="translate(270,0) scale(0.7)">'+screen(W,400,"",popup(450,180,"Safe Boot","Screen button 1: last project.  8: new project",560),["","","","","","","",""],highlight=(0,7))+'</g>'
    o+=text(0,150,"2. Choose",19,"bold")+text(0,180,"Button 1: last project",18)+text(0,206,"Button 8: new project",18)
    return svg(W,305,o,"Safe Boot")
@pic(4)
def _():
    b=song_body(); o=screen(W,500,"Song",b,TOOLS,title_right="LOOP: DROP")
    o+=text(740,146,"section line",16,"bold",ACCENT)+text(740,206,"~ variation",16,"bold")+line(585,200,732,200,RULE,2)+text(740,246,"selected slot",16,"bold")
    return svg(W,530,o,"Song tools")
@pic(5)
def _():
    b=song_body(sel=5,loop=(2,4),queued=5)+arrow(760,180,760,262,GREEN)+text(776,210,"jumps when",16,"bold",GREEN)+text(776,232,"the pattern",16,"bold",GREEN)+text(776,254,"ends",16,"bold",GREEN)
    return svg(W,530,screen(W,500,"Song",b,TOOLS,highlight=(2,),title_right="LOOP: DROP"),"Queued jump")
pic(6)(fig_variation); 
pic(7)(fig_colour_picker)
@pic(8)
def _():
    o=flow(4,[("Rec","red light on"),("More","button 8"),("More","button 8 again"),("Pattern Tools","button 5")],hi=(3,))
    b=text(30,90,"Page 1",18,"bold",MUTED)+text(30,170,"Page 2 (More)",18,"bold",MUTED)
    for r,l in enumerate((["Rotate","Shift Time","Humanise","Mutate","Roll","Track Length"],["Groove","Cut Up","Ghost Notes","Morph"])):
        for i,s in enumerate(l): b+=cell(30+i*141,100+r*80,134,s,size=17)
    o+='<g transform="translate(0,110)">'+screen(W,330,"Pattern Tools",b,["Rotate",("Shift","Time"),"Humanise","Mutate","Roll",("Track","Length"),"More","Back"],highlight=(6,))+'</g>'
    return svg(W,470,o,"Opening the Pattern Tools")
def grid(y,name,steps,n=16,w=48,x0=100):
    o=text(0,y+27,name,18,"bold")
    for i in range(n):
        v=steps.get(i); f={"K":BLOCK["blue"],"S":BLOCK["red"],"H":BLOCK["yellow"],"g":"#f7c3c0"}.get(v,"#fff" if (i//4)%2==0 else PANEL)
        o+=rect(x0+i*(w+2),y,w,38,f,INK if v else RULE,2 if v else 1,4)
        if v: o+=text(x0+i*(w+2)+w/2,y+26,{"g":"s"}.get(v,v),18,"bold" if v!="g" else "normal",INK,"middle")
    return o
@pic(9)
def _():
    o=text(0,22,"Before: two-step",19,"bold")+grid(38,"Kick",{0:"K",10:"K"})+grid(82,"Snare",{4:"S",12:"S"})
    o+=text(0,164,"After Ghost Notes on the snare track",19,"bold",ACCENT)+grid(180,"Kick",{0:"K",10:"K"})+grid(224,"Snare",{3:"g",4:"S",7:"g",9:"g",12:"S",15:"g"})
    o+=text(100,294,"S = snare,  s = quiet copy (ghost note)",18,"bold")
    return svg(W,306,o,"Ghost notes")
@pic(10)
def _():
    def row(y,name,L,col):
        o=text(0,y+25,name,18,"bold")
        for i in range(48):
            x=120+i*16; first=i%L==0
            o+=rect(x,y,14,34,col if (i%L)%4==0 else "#fff",INK if first else RULE,2.5 if first else 1,2)
        for i in range(0,48,L): o+=text(120+i*16,y+54,f"round {i//L+1}",16,"bold",MUTED)
        return o
    o=row(10,"Drums: 16",16,BLOCK["blue"])+row(90,"Hats: 12",12,BLOCK["yellow"])
    o+=line(120,2,120,130,ACCENT,3)+line(888,2,888,130,ACCENT,3)+text(120,178,"The two start together again only after 48 steps, three rounds of the pattern.",18,"bold")
    return svg(W,190,o,"Tracks of different lengths")
@pic(11)
def _():
    return svg(W,84,flow(4,[("Sample","Playback"),("Play mode","Slice or Beat Slice"),("More","button"),("Break Lab","button")],hi=(3,)),"Opening Break Lab")
def brk(x,y,w,h,hits,sel=None):
    o=""; xs=[h_[0] for h_ in hits]+[1.0]
    if sel is not None: o+=f'<rect x="{x+xs[sel]*w}" y="{y}" width="{(xs[sel+1]-xs[sel])*w}" height="{h}" fill="{ACCENT_BG}"/>'
    random.seed(4); pts=[]
    for i in range(int(w)*2):
        t=i/(w*2); a=0
        for p,g,d in hits:
            if t>=p: a=g*math.exp(-(t-p)*d)
        pts.append(f"{x+i/2:.1f},{y+h/2-(random.random()*2-1)*a*h*.46:.1f}")
    o+=f'<polyline fill="none" stroke="{INK}" stroke-width="1.2" points="{" ".join(pts)}"/>'
    for i,p in enumerate(xs[:-1]): o+=line(x+p*w,y-4,x+p*w,y+h+4,ACCENT if i in(sel,(sel if sel is not None else -9)+1) else "#6a6a6a",3 if i==sel else 1.6)
    return o
HITS=[(0,.95,22),(.125,.4,40),(.1875,.8,24),(.25,1,16),(.4375,.35,40),(.5625,.35,40),(.625,.9,22),(.6875,.4,40),(.75,1,16),(.9375,.4,40)]
@pic(12)
def _():
    b=brk(24,66,690,250,HITS,3)
    for i,s in enumerate(["4 of 10","+0 dB","Locked","172.0 BPM"]): b+=rect(734,66+i*62,146,52,"#fff",RULE,1.5,5)+text(807,99+i*62,s,19,"bold",INK,"middle")
    return svg(W,470,screen(W,440,"Break Lab",b,[("Slice","4"),("Move","349 ms"),("Cut By","Hits"),("Sensitivity","70"),("Gain","+0 dB"),("Reverse","Off"),("Lock","On"),"More"],highlight=(3,)),"Break Lab page 1")
@pic(13)
def _():
    o=""
    for k,(t,l,hi) in enumerate((("Page 4: length",[("Stretch","200 %"),("Length","Off"),("Cycle","800"),("Keep Time","On"),("Play Slice","640 ms"),"Reset Slice","Reset All","More"],(0,3)),("Page 5: sound",[("Pitch","-5"),("Filter","Off"),("Bits","Off"),("Attack","0 ms"),("Decay","Off"),"To All",("Play Slice","320 ms"),"More"],(0,)))):
        o+=f'<g transform="translate(0,{k*250})">'+screen(W,216,"Break Lab",text(24,86,t,22,"bold")+text(24,116,["Vintage stretch and note lengths for the slice you chose","Changes the slice you chose. To All copies it to every slice"][k],18),l,highlight=hi)+'</g>'
    return svg(W,494,o,"Break Lab pages 4 and 5")
@pic(14)
def _():
    cs=["#9cc3f5","#bfe3c0","#f8d98a","#f2b3ae","#d5bdf0"]; o=text(0,22,"100 %: the original, in grains",18,"bold")+text(0,130,"200 %: each grain twice, so it lasts twice as long at the same pitch",18,"bold")
    for i in range(5): o+=rect(i*84,36,82,50,cs[i],INK,2,4)+text(i*84+41,68,str(i+1),20,"bold",INK,"middle")
    for i in range(10): o+=rect(i*84,144,82,50,cs[i//2],INK,2,4)+text(i*84+41,176,str(i//2+1),20,"bold",INK,"middle")
    return svg(W,206,o,"How the Akaizer stretch works")
pic(15)(fig_crop)
@pic(16)
def _():
    b=text(24,80,"Bank",18,"bold",MUTED)+text(400,80,"Preset",18,"bold",MUTED)
    for i,s in enumerate(["Favourites","11 Reese Vol 2","12 Jungle Basses Vol 2","13 Rollers and Techstep","14 Speed Garage Vol 2"]): b+=rect(24,92+i*46,350,38,ACCENT_BG if i==1 else "#fff",ACCENT if i==1 else RULE,2,4)+text(38,118+i*46,s,19,"bold")
    for i,s in enumerate(["001  ...","002  ...  *","003  ...","004  ...","005  ..."]): b+=rect(400,92+i*46,470,38,ACCENT_BG if i==1 else "#fff",ACCENT if i==1 else RULE,2,4)+text(414,118+i*46,s,19,"bold")
    b+=text(610,164,"* = favourite (Insert)",17,"bold",ACCENT)
    return svg(W,470,screen(W,440,"CRAFTY Library",b,["Patches",("Bank","-"),("Bank","+"),("Export","Preset"),"","","Cancel","Load"],highlight=(1,2,7)),"CRAFTY library")
@pic(17)
def _():
    b=text(30,84,"How far each percentage goes",19,"bold",MUTED)+line(60,150,840,150,INK,4)
    for p,l in ((0,"the same"),(20,"a close relative"),(50,"a cousin"),(80,"a stranger"),(100,"a new sound")):
        x=60+7.8*p; b+=f'<circle cx="{x}" cy="150" r="{13 if p==20 else 9}" fill="{ACCENT if p==20 else INK}"/>'+text(x,124,f"{p} %",20,"bold",ACCENT if p==20 else INK,"middle")+text(min(max(x,72),812),188,l,17,"bold",INK,"middle")
    return svg(W,340,screen(W,310,"CRAFTY Mutate",b,[("Mutate","20%"),"Undo","Revert","Keep",("Save As","Preset"),"Locks","Random","Back"],highlight=(0,)),"Mutate")
@pic(18)
def _():
    o=rect(0,70,220,80,"#fff",INK,3,8)+text(110,104,"Your sound",20,"bold",INK,"middle")+text(110,132,"in Edit Patch",17,"normal",INK,"middle")
    o+=arrow(226,92,320,48)+arrow(226,128,320,176)
    for y,a,b_,c,d in ((10,"Save As","button 2","Patches","Load Patch"),(138,"Random, Save As Preset","CRAFTY only","My Presets","Load Patch > Library CRAFTY")):
        o+=rect(326,y,240,74,ACCENT_BG,ACCENT,3,8)+text(446,y+32,a,18,"bold",INK,"middle")+text(446,y+58,b_,17,"normal",INK,"middle")+arrow(572,y+37,622,y+37)
        o+=rect(628,y,268,74,"#fff",INK,2,8)+text(762,y+32,c,19,"bold",INK,"middle")+text(762,y+58,d,17,"normal",INK,"middle")
    return svg(W,222,o,"Saving a sound")
@pic(19)
def _():
    b=""
    for s,(t,l) in enumerate((("/Samples",["[Breaks]","[Bass]","[Vocals]","amen_170.wav","readme.txt"]),("/Samples/Jungle",["..","think_172.wav"]))):
        x=20+s*440; b+=rect(x,60,420,300,"#fff",ACCENT if s==0 else RULE,3 if s==0 else 1.5,6)+text(x+14,88,t,19,"bold",ACCENT if s==0 else MUTED)
        for i,f in enumerate(l):
            if s==0 and i==0: b+=rect(x+8,100,404,38,ACCENT_BG,ACCENT,2,4)
            b+=text(x+20,127+i*44,f,20,"bold")
    b+=text(230,346,"active side",17,"bold",ACCENT,"middle")+rect(300,196,300,44,"#fff",ACCENT,2,22)+text(410,225,"[Breaks] copies here",18,"bold",ACCENT,"middle")+arrow(520,218,588,218)
    return svg(W,480,screen(W,450,"File Manager",b,["Enter",("New","Folder"),"Preview","Copy","Move","Delete","Rename","Back"],highlight=(3,)),"File Manager")
@pic(20)
def _():
    a=[("1. The break","Break Lab"),("2. Make it yours","Cut Up, Roll"),("3. The bass","REESE, SUB2")]; b=[("4. The air","CRAFTY, Akaizer"),("5. Arrangement","Variations"),("6. Perform","Loop Section")]
    return svg(W,196,flow(4,a,gap=48,h=80)+flow(110,b,gap=48,h=80)+line(874,84,874,97,ACCENT,3)+line(874,97,20,97,ACCENT,3)+line(20,97,20,108,ACCENT,3),"Six stages")
@pic(21)
def _():
    o=""
    for r,(n,on) in enumerate((("C1:3",(1,0,0,0)),("C !L",(0,1,1,1)))):
        y=40+r*56; o+=text(0,y+30,["Open hat","Next step"][r],18,"bold")+text(120,y+30,n,20,"bold",ACCENT)
        for i in range(8):
            v=on[i%4]; o+=rect(210+i*85,y,78,44,BLOCK["yellow"] if v else "#fff",INK if v else RULE,2 if v else 1.2,5)+text(249+i*85,y+29,"plays" if v else "rests",17,"bold" if v else "normal",INK if v else MUTED,"middle")
    for i in range(8): o+=text(249+i*85,26,f"pass {i+1}",17,"bold",MUTED,"middle")
    return svg(W,146,o,"Chance conditions")
import re
if __name__=="__main__":
    for n,f in sorted(P.items()):
        s=f(); m=re.search(r'viewBox="0 0 (\d+) (\d+)"',s); s=s.replace(m[0],f'viewBox="-8 -4 {int(m[1])+16} {int(m[2])+8}"'); out(f"pic{n:02d}",s,1500)
