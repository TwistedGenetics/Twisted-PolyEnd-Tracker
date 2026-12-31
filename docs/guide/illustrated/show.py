import os; from figs import *
import subprocess; HERE = os.path.dirname(os.path.abspath(__file__))
def out(n,s,w=1400):
    open(f'{HERE}/{n}.svg','w').write(s.replace('width="100%"','')); subprocess.run(['rsvg-convert','-w',str(w),'-b','white','-o',f'{HERE}/{n}.png',f'{HERE}/{n}.svg'],check=True)
