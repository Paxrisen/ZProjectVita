#!/usr/bin/env python3
"""LiveArea-Bilder aus pkg/quelle/asset_pack.jpg (vom Nutzer) -> pkg/sce_sys. Farben an das Hauptmenue des Spiels angeglichen."""
import cv2,numpy as np
from PIL import Image
im=cv2.imread('pkg/quelle/asset_pack.jpg')
def grade(a):
    """warm und kraeftig wie das Hauptmenue; olivgruene Ruestung -> Rot des Spielers"""
    h=cv2.cvtColor(a,cv2.COLOR_BGR2HSV).astype(np.float32); H,S,V=h[...,0]*2,h[...,1]/255,h[...,2]/255
    lab=cv2.cvtColor(a,cv2.COLOR_BGR2LAB).astype(np.float32); aa=lab[...,1]-128; bb=lab[...,2]-128
    m=np.clip((H-41)/7,0,1)*np.clip((110-H)/15,0,1)*np.clip((S-.10)/.10,0,1)*np.clip((.80-V)/.12,0,1)*np.clip((2.5-aa)/3,0,1)
    return cv2.GaussianBlur(m,(0,0),.8)
def color(a,box=None):
    m=grade(a)
    if box is not None:
        k=np.zeros(m.shape,np.float32); cv2.fillPoly(k,[np.int32(np.array(box)*[a.shape[1],a.shape[0]])],1); m*=cv2.GaussianBlur(k,(0,0),2)
    f=a.astype(np.float32)/255; g=f@np.float32([.114,.587,.299]); red=np.stack([g*.36,g*.42,np.minimum(g*1.55+.05,1)],-1)
    f=f*(1-m[...,None]*.85)+red*(m[...,None]*.85)
    f=np.clip(f,0,1)**np.float32([1.42,1.20,1.04]); g=(f@np.float32([.114,.587,.299]))[...,None]; f=g+(f-g)*1.22
    f=np.clip((f-.5)*1.12+.47,0,1); return (f*255).astype(np.uint8)
def up(a,w,h):
    a=cv2.resize(a,(w,h),interpolation=cv2.INTER_AREA if w<a.shape[1] else cv2.INTER_LANCZOS4); b=cv2.GaussianBlur(a,(0,0),1.1); return cv2.addWeighted(a,1.45,b,-.45,0)
def stripes(w,h):
    s=np.zeros((h*4,w*4,3),np.uint8); s[:]=(24,28,30)
    for x in range(-h*4,w*4+h*4,h*8): cv2.fillPoly(s,[np.int32([[x,h*4],[x+h*4,0],[x+h*8,0],[x+h*4,h*4]])],(28,150,196))
    s=cv2.resize(s,(w,h),interpolation=cv2.INTER_AREA); s[:2]=s[-2:]=(14,16,18); return s
def save(a,p,mode=256):
    Image.fromarray(cv2.cvtColor(a,cv2.COLOR_BGR2RGB)).quantize(mode,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.FLOYDSTEINBERG).save(p)
R=[(.56,.0),(1,.0),(1,1),(.40,1),(.40,.55),(.56,.45)]      # Bereich der Roboter
bild=im[392:686,82:648]; L='pkg/sce_sys/livearea/contents/'
for w,h,p in((840,500,L+'bg.png'),(960,544,'pkg/sce_sys/pic0.png')):
    ih=round(w*bild.shape[0]/bild.shape[1]); o=np.zeros((h,w,3),np.uint8); y=(h-ih)//2; b=color(up(bild,w,ih),R); o[y:y+ih]=b; o[:y]=stripes(w,y); o[y+ih:]=stripes(w,h-y-ih); save(o,p)
s=color(im[58:382,700:1274],[(.62,.12),(.97,.12),(.97,.93),(.48,.93),(.48,.52),(.62,.45)]); s=up(s,280,158)
for cx,cy,u,v in((0,0,1,1),(279,0,-1,1),(0,157,1,-1),(279,157,-1,-1)): cv2.fillPoly(s,[np.int32([[cx,cy],[cx+u*9,cy],[cx,cy+v*9]])],(22,26,30))
save(s,L+'startup.png')
i=color(im[58:332,371:646],[(.2,.15),(.85,.15),(.85,.85),(.2,.85)]); n=i.shape[0]; yy,xx=np.mgrid[:i.shape[0],:i.shape[1]]; d=np.hypot(yy-i.shape[0]/2,xx-i.shape[1]/2); i[d>n/2-1]=(22,26,30); save(up(i,128,128),'pkg/sce_sys/icon0.png')
