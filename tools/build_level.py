import flashrender as fr, numpy as np, json, os
from PIL import Image
OUT='/home/claude/work/psp/'
S=0.68; x0,y0,w,h=-3000,-200,5800,1140
W=int(w*S); H=int(h*S)
f=fr.ROOT_TL[11]
# ---- background ----
fr.SKIP_CHARS.clear(); fr.SKIP_CHARS.update({822,634,705,731,742,312,738}); fr.COVER_ONLY=False
cv=fr.Canvas(x0,y0,W,H,S)
for dp,e in sorted(f.items()):
    if e['ch'] is None or e['name'] in ('playerL','playerB','crosshair','HUD'): continue
    fr.render_char(cv,e['ch'],e['m'],e['alpha'])
im=cv.to_img(); bg=Image.new('RGB',im.size,(0,0,0)); bg.paste(im,(0,0),im)
TX=(W+511)//512; TY=(H+511)//512
for fn in os.listdir(OUT+'assets'):
    if fn.startswith('lv1_'): os.remove(OUT+'assets/'+fn)
used=[[0]*TX for _ in range(TY)]
for ty in range(TY):
    for tx in range(TX):
        t=Image.new('RGB',(512,512),(0,0,0)); t.paste(bg.crop((tx*512,ty*512,min(W,(tx+1)*512),min(H,(ty+1)*512))),(0,0))
        if np.array(t).max()>6:
            t.save(OUT+f'assets/lv1_{ty}_{tx}.png',optimize=True); used[ty][tx]=1
# ---- collision: polygon coverage of the lvl clip (ignores fill alpha like Flash hitTest), minus window and door ----
fr.SKIP_CHARS.clear(); fr.SKIP_CHARS.update({856,857}); fr.COVER_ONLY=True
cv2=fr.Canvas(x0,y0,W,H,S)
for dp,e in sorted(f.items()):
    if e['name']=='lvl': fr.render_char(cv2,e['ch'],e['m'],1.0)
a=np.array(cv2.to_img())[...,3]>40
packed=np.packbits(a,axis=1); open(OUT+'assets/level1.col','wb').write(packed.tobytes())
np.save('/home/claude/work/newcol.npy',a)
# ---- header ----
enemies=[(e['m'][4],e['m'][5]) for dp,e in sorted(f.items()) if e['ch']==312]
pl=[e for e in f.values() if e['name']=='playerL'][0]['m']
hh=['#ifndef LEVEL_H\n#define LEVEL_H',
 f'#define LV_X0 {x0}.0f\n#define LV_Y0 {y0}.0f\n#define LV_W {W}\n#define LV_H {H}\n#define LV_S {S}f\n#define LV_STRIDE {packed.shape[1]}\n#define LV_TX {TX}\n#define LV_TY {TY}',
 'static const unsigned char LV_USED[LV_TY][LV_TX]={'+','.join('{'+','.join(map(str,r))+'}' for r in used)+'};',
 f'#define PLAYER_X {pl[4]}f\n#define PLAYER_Y {pl[5]}f\n#define N_ENEMIES {len(enemies)}',
 'static const float ENEMY_POS[N_ENEMIES][2]={'+','.join(f'{{{x}f,{y}f}}' for x,y in enemies)+'};','#endif']
open(OUT+'src/level.h','w').write('\n'.join(hh)+'\n')
print('level',W,H,'tiles',TX,TY,'used',sum(map(sum,used)),'solid frac',a.mean())
