from pathlib import Path
from ctypes import CDLL, c_void_p, c_char_p, c_size_t, c_int, string_at
from functools import lru_cache
import math, struct
import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

import sys
LIGHT = '--light' in sys.argv
ROOT=Path(__file__).resolve().parents[1]
CUR=ROOT/('Light' if LIGHT else 'Cursors')
SIZES=(32,40,48,56,64,72,80,96,128)
FRAMES=30
FACTOR=.80
N=480
VIEW=48/FACTOR
K=N/VIEW
PADDING=(VIEW-48)/2
HOT={'Arrow':(8,5),'Help':(8,5),'AppStarting':(8,5),'Wait':(24,24),'Crosshair':(24,24),
     'IBeam':(24,24),'NWPen':(7,40),'No':(24,24),'SizeNS':(24,24),'SizeWE':(24,24),
     'SizeNWSE':(24,24),'SizeNESW':(24,24),'SizeAll':(24,24),'UpArrow':(24,5),
     'Hand':(19,5),'Pin':(15,6),'Person':(15,6)}
NAMES={'Arrow':'正常选择','Help':'帮助选择','AppStarting':'后台运行','Wait':'忙碌','Crosshair':'精确选择',
       'IBeam':'文本选择','NWPen':'手写','No':'不可用','SizeNS':'垂直调整','SizeWE':'水平调整',
       'SizeNWSE':'对角调整 ↘','SizeNESW':'对角调整 ↙','SizeAll':'移动','UpArrow':'候选选择',
       'Hand':'链接选择','Pin':'位置选择','Person':'人员选择'}
def hotspot(role,n):
    return tuple(round((v+6)*n/60) for v in HOT[role])

lib=CDLL('librsvg-2.so.2')
def func(name, res, *params):
    f=getattr(lib,name)
    f.restype=res
    f.argtypes=list(params)
    return f
new_svg=func('rsvg_handle_new_from_data', c_void_p,c_char_p,c_size_t,c_void_p)
render=func('rsvg_handle_get_pixbuf',c_void_p,c_void_p)
pixels=func('gdk_pixbuf_get_pixels',c_void_p,c_void_p)
stride=func('gdk_pixbuf_get_rowstride',c_int,c_void_p)
unref=func('g_object_unref',None,c_void_p)

def draw_mask(body, move=(0,0), transform=''):
    svg=(f'<svg xmlns="http://www.w3.org/2000/svg" width="{N}" height="{N}" viewBox="0 0 {VIEW} {VIEW}">'
         f'<g stroke-linejoin="round" stroke-linecap="round" transform="translate({move[0]} {move[1]}) {transform}">'
         +body+'</g></svg>').encode()
    src=new_svg(svg,len(svg),None)
    if not src: raise ValueError(body)
    raw=render(src)
    if not raw: raise ValueError(svg)
    nbytes=stride(raw)
    im=Image.frombytes('RGBA',(N,N),string_at(pixels(raw),nbytes*N),'raw','RGBA',nbytes,1).getchannel('A')
    unref(raw);unref(src)
    return im

y,x=np.mgrid[:N,:N].astype(np.float32)/K
def grad(stops,field):
    data=np.zeros((N,N,3),np.uint8)
    for j in range(3):
        data[:,:,j]=np.interp(field,[s[0] for s in stops],[s[1][j] for s in stops])
    return Image.fromarray(data)
along=((y-PADDING)+.23*(x-PADDING)-7.3)/36
INK=grad([(0,(15,24,40)),(.45,(28,45,68)),(.74,(37,63,93)),(1,(65,107,148))],along)
ICE=grad([(0,(255,255,255)),(.54,(244,251,255)),(1,(185,225,255))],along)
BLUE=grad([(0,(22,83,188)),(.52,(34,143,236)),(1,(86,214,255))],(x+y-2*PADDING-32)/24)
FACE, RIM = (ICE, INK) if LIGHT else (INK, ICE)
BADGE = [(0,(239,253,255)),(1,(118,201,255))] if LIGHT else [(0,(77,207,255)),(1,(33,104,225))]
BRIGHT=grad(BADGE,(x+y-2*PADDING-33)/21)
def paint(mask,fill,alpha=1):
    layer=fill.copy().convert('RGBA') if isinstance(fill,Image.Image) else Image.new('RGBA',(N,N),fill)
    layer.putalpha(mask if alpha==1 else mask.point(lambda n:round(n*alpha)))
    return layer
def clear():
    return Image.new('RGBA',(N,N))
def shape(d,stroke=0):
    if stroke:return f'<path d="{d}" stroke="black" fill="none" stroke-width="{stroke}"/>'
    return f'<path d="{d}" fill="black" fill-rule="evenodd"/>'
def circle(cx,cy,r,stroke=0):
    s=f'fill="none" stroke="black" stroke-width="{stroke}"' if stroke else 'fill="black"'
    return f'<circle cx="{cx}" cy="{cy}" r="{r}" {s}/>'
def offset(role,n):
    # Place each vector anchor at the precise pixel chosen in the CUR directory.
    hx,hy=hotspot(role,n)
    tx,ty=HOT[role]
    return ((hx+.5)*VIEW/n-tx, (hy+.5)*VIEW/n-ty)
def spread(mask,px):
    if px<=.01:return mask
    result=Image.new('L',mask.size)
    rad=px*K
    for angle in np.linspace(0,2*math.pi,22,endpoint=False):
        moved=Image.new('L',mask.size)
        moved.paste(mask,(round(math.cos(angle)*rad),round(math.sin(angle)*rad)))
        result=ImageChops.lighter(result,moved)
    return ImageChops.lighter(result,mask)
def effect(mask,rim,fill=FACE,light=.38,blur=2.45):
    border=spread(mask,rim)
    glow=Image.new('L',mask.size)
    glow.paste(border,(round(.7*K),round(K)))
    out=paint(glow.filter(ImageFilter.GaussianBlur(K*blur)),(55,155,252),light)
    shadow=Image.new('L',mask.size)
    shadow.paste(mask,(round(.15*K),round(.72*K)))
    out.alpha_composite(paint(shadow.filter(ImageFilter.GaussianBlur(K*.82)),(8,23,44),.32))
    out.alpha_composite(paint(border,RIM))
    out.alpha_composite(paint(mask,fill))
    return out

def frame_from_cur(blob,n):
    for i in range(struct.unpack_from('<H',blob,4)[0]):
        width,height,pal,z,hx,hy,sz,pos=struct.unpack_from('<BBBBHHII',blob,6+16*i)
        if width==n:
            return Image.frombytes('RGBA',(n,n),blob[pos+40:pos+40+4*n*n],'raw','BGRA',0,-1)
    raise ValueError(n)
from arrow_art import make_frame
arrows={n:make_frame(n,hotspot('Arrow',n),LIGHT) for n in SIZES}
def finish(layer,n):
    return layer.resize((n,n),Image.Resampling.LANCZOS)

HAND="""M16.08 8.4 Q16 5.15 18.92 5.15 Q21.65 5.15 21.73 8.4
L21.89 17.7 C22.28 14.37 27.01 14.47 27.65 18.09
Q27.78 18.77 27.83 19.28 C28.68 16.68 32.87 17.05 33.41 20.75
L33.52 21.72 C34.93 19.5 38.37 20.9 38.4 23.56
L38.43 28.8 C38.43 33.6 36.1 35.32 35.38 38.37
L35.14 39.93 C35.07 40.52 34.55 40.91 33.79 40.91
L19.83 40.91 Q18.69 40.91 18.39 39.93 C17.07 35.71 12.74 33.38 10.05 28.41
L7.91 24.56 C6.34 21.37 9.36 19.16 12.17 21.1 L16.07 24.39 Z"""
SEAMS="M21.83 16.5 L21.95 22.3 M27.69 17.63 L27.93 23.17 M33.34 19.63 L33.62 24.4"
# Resizing heads have the same slight inward sweep as the normal arrow.
DOUBLE="""M5.6 23.34 L15.71 16.73 Q17.18 15.8 16.7 17.58 L15.41 22.17
L32.59 22.17 L31.3 17.58 Q30.82 15.8 32.29 16.73 L42.4 23.34
Q43.38 24 42.4 24.66 L32.29 31.27 Q30.82 32.2 31.3 30.42 L32.59 25.83
L15.41 25.83 L16.7 30.42 Q17.18 32.2 15.71 31.27 L5.6 24.66 Q4.62 24 5.6 23.34Z"""
MOVE="""M23.35 4.72 Q24 3.76 24.65 4.72 L30.21 12.76 Q30.84 13.85 29.51 13.59
L25.67 12.68 L25.67 24.3 L22.33 24.3 L22.33 12.68 L18.49 13.59
Q17.16 13.85 17.79 12.76 Z"""
UP="""M23.45 5.7 Q24 4.48 24.55 5.7 L37.22 36.25 Q37.95 38.09 36.18 37.29
L25.14 31.96 Q24 31.34 22.86 31.96 L11.82 37.29 Q10.05 38.09 10.78 36.25Z"""

def static(role,n):
    off=offset(role,n)
    rim=max(.94,.90*VIEW/n)
    def mask(form,transform=''):
        return draw_mask(form,off,transform)
    if role=='Arrow':return arrows[n]
    if role=='Help':
        disk=mask(circle(33.4,10.85,7.95))
        out=effect(disk,rim*.85,BRIGHT,.40,1.9)
        query='M30.55 8.57 C30.68 4.98 36.73 5.04 36.52 8.69 C36.4 10.84 33.48 10.65 33.48 12.54'
        out.alpha_composite(paint(mask(shape(query,2.19)+circle(33.48,15.33,1.18)),((12,53,115) if LIGHT else (255,255,255))))
        return Image.alpha_composite(arrows[n],finish(out,n))
    if role in ('SizeNS','SizeWE','SizeNWSE','SizeNESW'):
        angle={'SizeWE':0,'SizeNS':90,'SizeNWSE':45,'SizeNESW':-45}[role]
        scale=1.07 if abs(angle)==45 else 1
        transform=f'translate(24 24) rotate({angle}) scale({scale}) translate(-24 -24)'
        return finish(effect(mask(shape(DOUBLE),transform),rim,light=.30,blur=2.05),n)
    if role=='SizeAll':
        cross=''.join(f'<g transform="rotate({d} 24 24)">{shape(MOVE)}</g>' for d in (0,90,180,270))
        out=effect(mask(cross),rim*.95,light=.29,blur=2.15)
        out.alpha_composite(paint(mask(circle(24,24,1.19)),((21,93,183) if LIGHT else (162,227,255))))
        return finish(out,n)
    if role=='UpArrow':
        return finish(effect(mask(shape(UP)),rim,light=.49),n)
    if role=='IBeam':
        base='M24 11.2 L24 36.8 M17.65 8.45 Q24 8.45 24 12 Q24 8.45 30.35 8.45 M17.65 39.55 Q24 39.55 24 36 Q24 39.55 30.35 39.55'
        return finish(effect(mask(shape(base,2.58)),rim*.79,light=.18,blur=1.8),n)
    if role=='Crosshair':
        parts='M24 6.8 V19 M24 29 V41.2 M6.8 24 H19 M29 24 H41.2'
        out=effect(mask(shape(parts,2.62)),rim*.78,light=.22,blur=1.6)
        out.alpha_composite(effect(mask(circle(24,24,1.52)),rim*.66,(26,132,230),.08,1))
        return finish(out,n)
    if role=='No':
        sign=circle(24,24,14.5,4.32)+shape('M13.8 13.8 L34.2 34.2',4.38)
        return finish(effect(mask(sign),rim,light=.34,blur=2.3),n)
    if role=='NWPen':
        pen="""M7.75 40.28 Q6.82 40.55 7.1 39.55 L9.65 29.57 Q9.79 28.86 10.38 28.14
        L30.61 7.67 Q33.22 5.07 35.94 7.48 L40.04 11.54 Q42.48 14.06 39.61 16.92
        L19.28 37.05 Q18.75 37.64 17.95 37.82Z"""
        out=effect(mask(shape(pen)),rim,light=.36,blur=2.3)
        out.alpha_composite(paint(mask(shape('M10.75 30.48 L16.94 36.64 L10.31 38.15 L9.13 37Z')),((31,63,103) if LIGHT else (204,232,255))))
        out.alpha_composite(paint(mask(shape('M28.23 11.8 L35.51 19.08',2.9)),((16,111,217) if LIGHT else (73,181,255))))
        out.alpha_composite(paint(mask(shape('M13.48 28.98 L25.83 16.58',1.19)),((27,118,205) if LIGHT else (142,210,255)),.92 if LIGHT else .80))
        return finish(out,n)
    if role in ('Hand','Pin','Person'):
        q='' if role=='Hand' else 'translate(-4 1)'
        out=effect(mask(shape(HAND),q),rim,light=.39,blur=2.35)
        fingers=mask(shape(SEAMS,1.38 if n<42 else 1.19),q)
        out.alpha_composite(paint(fingers,((18,43,76) if LIGHT else (213,236,255)),.95 if LIGHT else .92))
        if role=='Pin':
            pin="""M34 18.84 C32.84 18.84 27.21 12.37 27.21 8.94
            A6.79 6.79 0 1 1 40.79 8.94 C40.79 12.37 35.16 18.84 34 18.84Z"""
            out.alpha_composite(effect(mask(shape(pin)),rim*.89,BRIGHT,.38,1.75))
            out.alpha_composite(paint(mask(circle(34,8.88,2.62)),((12,53,115) if LIGHT else (255,255,255))))
        if role=='Person':
            badge=circle(34,6.79,4.12)+shape('M26.26 16.98 C26.26 9.78 41.74 9.78 41.74 16.98 Q41.74 18.07 40.36 18.07 L27.64 18.07 Q26.26 18.07 26.26 16.98Z')
            out.alpha_composite(effect(mask(badge),rim*.9,BRIGHT,.34,1.52))
        return finish(out,n)
    raise ValueError(role)

@lru_cache(maxsize=18)
def wheel_layers(role,n):
    tiny=role=='AppStarting'
    off=offset(role,n)
    cx,cy,r,w=(33.72,10.75,6.3,3.95) if tiny else (24,24,13.23,5.7)
    ring=draw_mask(circle(cx,cy,r,w),off)
    base=effect(ring,max(.89,.84*VIEW/n) * (.86 if tiny else 1),light=.48,blur=1.82 if tiny else 2.7)
    angles=(np.arctan2(y-cy-off[1]+.5/K,x-cx-off[0]+.5/K)/math.tau+.25)%1
    field=Image.fromarray((angles*255).astype('uint8'))
    return base,ring,field,(cx+off[0],cy+off[1],r,w)
def animated(role,n,i):
    base,ring,angles,(cx,cy,r,w)=wheel_layers(role,n)
    out=base.copy()
    phase=(i/FRAMES+.12)%1
    stops=[(0,(10,63,165)),(.15,(20,134,241)),(.45,(99,200,255)),(.69,(191,237,255)),(.79,(223,251,255))] if LIGHT else [(0,(142,237,255)),(.15,(48,186,255)),(.45,(25,112,230)),(.69,(22,81,188)),(.79,(30,70,128))]
    distance=(phase-np.arange(256)/255)%1
    palette=np.stack([np.interp(distance,[s[0] for s in stops],[s[1][k] for s in stops]) for k in range(3)],axis=1)
    sweep=angles.copy()
    sweep.putpalette(palette.astype(np.uint8).tobytes())
    color=sweep.convert('RGBA')
    alpha=np.interp(distance,[.0,.42,.65,.79,1],[255,255,169,0,0]).astype('uint8')
    color.putalpha(ImageChops.multiply(angles.point(alpha.tolist()),ring))
    out.alpha_composite(color)
    a=math.tau*phase-math.pi/2
    dot=(cx+r*math.cos(a),cy+r*math.sin(a))
    draw=ImageDraw.Draw(out)
    dr=w*.49
    draw.ellipse(tuple(round(p*K) for p in [dot[0]-dr,dot[1]-dr,dot[0]+dr,dot[1]+dr]), fill=((11,66,168) if LIGHT else (144,237,255)))
    frame=finish(out,n)
    return Image.alpha_composite(arrows[n],frame) if role=='AppStarting' else frame
