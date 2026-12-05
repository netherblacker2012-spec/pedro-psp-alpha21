import flashrender as fr, numpy as np, json, math
from PIL import Image
OUT='/home/claude/work/psp/'
S=0.68; SG=S*0.5
fr.SKIP_CHARS.clear(); fr.SKIP_CHARS.add(696)
PAD=150
def render(cid, M, frame=0, scale=SG, pad=PAD, children=None):
    c=fr.Canvas(-pad,-pad*1.3,pad*2*scale,pad*2.3*scale,scale)
    if children is None: fr.render_char(c,cid,M,1.0,frame)
    else:
        for (ch,m) in children: fr.render_char(c,ch,fr.mmul(M,m),1.0,0)
    im=c.to_img(); bb=im.getbbox()
    if not bb: return None
    px,py=pad*scale,pad*1.3*scale
    return im.crop(bb),px-bb[0],py-bb[1]
atl={}   # atlas name -> list of (key, img, px, py)
def put(atlas,key,res,extra=None):
    if res is None: return False
    atl.setdefault(atlas,[]).append((key,res[0],res[1],res[2],extra)); return True
# ---- legs clips ----
OFF={697:(0.5,2.0),698:(0.5,2.0),699:(0.5,2.0),702:(-6.0,0.0),703:(0.5,2.0),704:(0.5,2.0)}
clips=[(697,'legs0'),(698,'legs0'),(703,'legs0'),(699,'legs1'),(702,'legs1'),(704,'legs1')]
clipinfo={}
for cid,atlas in clips:
    tl=fr.sprite_tl(cid); n=len(tl); ox,oy=OFF[cid]; frames=[]
    for i in range(n):
        bp=[e for e in tl[i].values() if e['name']=='bodyPos']
        bx,by=(bp[0]['m'][4]+ox,bp[0]['m'][5]+oy) if bp else (ox,oy)
        res=render(cid,(1,0,0,1,ox,oy),i)
        if res is None:   # empty frame: 1x1 transparent
            res=(Image.new('RGBA',(1,1),(0,0,0,0)),0,0)
        key=f'c{cid}_{i}'; put(atlas,key,res,(bx*SG,by*SG)); frames.append(key)
    clipinfo[cid]=frames
# ---- body parts per weapon ----
tl731=fr.sprite_tl(731)
parts={}
for w in range(7):
    f=tl731[w]; body=[e for e in f.values() if e['name']=='body'][0]; Mb=body['m']
    btl=fr.sprite_tl(body['ch'])[0]
    others=[(e['ch'],e['m']) for dp,e in sorted(btl.items()) if e['name'] not in ('arm1','arm2','head') and e['ch'] is not None]
    put('body',f'torso{w}',render(None,Mb,0,children=others),(0.0,0.0)); parts[f'torso{w}']=1
    for nm in ('arm1','arm2','head'):
        e=[e for e in btl.values() if e['name']==nm]
        if not e: continue
        e=e[0]; m=e['m']
        pv=(Mb[4]+m[4],Mb[5]+m[5])               # pivot in playerB flash px
        lin=(m[0],m[1],m[2],m[3],0,0)
        res=render(e['ch'],lin,0)
        put('body',f'{nm}_{w}',res,(pv[0]*SG,pv[1]*SG)); parts[f'{nm}_{w}']=1
# ---- pack atlases ----
place={}
for an,items in atl.items():
    x=y=rowh=0; AW=512
    for key,im,px,py,extra in items:
        if x+im.width>AW: x=0; y+=rowh+1; rowh=0
        place[key]=(an,x,y,im.width,im.height,int(round(px)),int(round(py)),extra); x+=im.width+1; rowh=max(rowh,im.height)
    H=y+rowh+1
    print(an,'height',H,'items',len(items)); assert H<=512,an
    img=Image.new('RGBA',(512,512),(0,0,0,0))
    for key,im,px,py,extra in items:
        p=place[key]; img.paste(im,(p[1],p[2]))
    img.save(OUT+f'assets/pl_{an}.png',optimize=True)
def cs(key):
    an,x,y,w,h,px,py,ex=place[key]
    return '{%d,%d,%d,%d,%d,%d,%.2ff,%.2ff}'%(x,y,w,h,px,py,ex[0],ex[1])
h=['#ifndef PLAYER_H\n#define PLAYER_H','typedef struct{int x,y,w,h,px,py; float bx,by;}PSpr;']
names={697:'IDLE',698:'RUN',703:'RUNB',699:'AIR',702:'ROLL',704:'CROUCH'}
for cid,fr_ in clipinfo.items():
    nm=names[cid]
    h.append(f'#define N_{nm} {len(fr_)}\nstatic const PSpr PL_{nm}[N_{nm}]={{'+','.join(cs(k) for k in fr_)+'};')
    h.append(f'#define TEX_{nm} {0 if place[fr_[0]][0]=="legs0" else 1}')
h.append('static const PSpr PL_TORSO[7]={'+','.join(cs(f'torso{w}') for w in range(7))+'};')
for nm in ('arm1','arm2','head'):
    h.append(f'static const PSpr PL_{nm.upper()}[7]={{'+','.join(cs(f'{nm}_{w}') for w in range(7))+'};')
h.append('#endif')
open(OUT+'src/player.h','w').write('\n'.join(h)+'\n')
print({n:len(clipinfo[c]) for c,n in names.items()})
