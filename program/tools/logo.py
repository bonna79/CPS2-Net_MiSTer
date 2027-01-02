#!/usr/bin/env python3
"""docs/logo.png -> src/logo.h: the logo as runs of three kinds of dot (0 outside, 1 blue, 2 yellow), for the menu. A row equal to the one above is one byte. GPL-3.0-or-later"""
import os; import numpy as np; from PIL import Image
H=os.path.dirname(os.path.abspath(__file__))+'/../'; a=Image.open(H+'../docs/logo.png').convert('RGBA'); a=a.crop(a.getchannel('A').point(lambda v:255*(v>127)).getbbox())
W=2000; a=np.array(a.resize((W,round(W*a.height/a.width)),Image.BOX)).astype(int); k=np.where(a[...,3]<128,0,np.where(a[...,0]>126,2,1)); o=[]; last=None
for r in k:
    if last is not None and (r==last).all(): o.append(255); continue
    last=r; e=np.r_[np.flatnonzero(np.diff(r))+1,W]; o.append(len(e)); s=0
    for x in e: n=int(x-s); v=int(r[s])<<14|n; o+=[v>>8,v&255]; s=x
open(H+'src/logo.h','w').write(f'/* made by tools/logo.py from docs/logo.png. Rows: 255 = same as above, or the number of runs, then 2 bytes each: kind << 14 | length */\n#define LOGO_W {W}\n#define LOGO_H {len(k)}\nstatic const unsigned char LOGO[] = {{\n'+'\n'.join(','.join(map(str,o[i:i+40]))+',' for i in range(0,len(o),40))+'};\n'); print(len(o),'bytes',W,len(k))
