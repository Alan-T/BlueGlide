from art import CUR,static,animated,FRAMES,SIZES,HOT,hotspot
from struct import pack
from PIL import Image
import numpy as np

def dib(frame):
    width,height=frame.size
    head=pack('<IiiHHIIiiII',40,width,height*2,1,32,0,4*width*height,0,0,0,0)
    raw=frame.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
    andmask=np.zeros((height,(width+31)//32*4),np.uint8)
    andmask[:,:(width+7)//8]=np.packbits(np.asarray(raw.getchannel('A'))==0,axis=1)
    return head+raw.tobytes('raw','BGRA')+andmask.tobytes()

def make_cur(role,i=None):
    entries,data=[],[]
    pos=6+16*len(SIZES)
    for n in SIZES:
        img=static(role,n) if i is None else animated(role,n,i)
        sub=dib(img)
        hx,hy=hotspot(role,n)
        entries.append(pack('<BBBBHHII',n,n,0,0,hx,hy,len(sub),pos))
        data.append(sub)
        pos+=len(sub)
    return pack('<HHH',0,2,len(entries))+b''.join(entries+data)

def chunk(kind,data):
    return kind+pack('<I',len(data))+data+b'\0'*(len(data)%2)

def make_ani(role):
    head=chunk(b'anih',pack('<9I',36,FRAMES,FRAMES,0,0,0,0,2,1))
    payload=b''.join(chunk(b'icon',make_cur(role,i)) for i in range(FRAMES))
    return chunk(b'RIFF',b'ACON'+head+chunk(b'LIST',b'fram'+payload))

if __name__=='__main__':
    CUR.mkdir(exist_ok=True)
    for role in HOT:
        if role in ('AppStarting','Wait'):
            file=CUR/(role+'.ani')
            file.write_bytes(make_ani(role))
        else:
            file=CUR/(role+'.cur')
            file.write_bytes(make_cur(role))
        print(file.name,file.stat().st_size,flush=True)
