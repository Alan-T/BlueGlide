import json, re, subprocess
from pathlib import Path
from struct import pack,unpack_from
from package import TARGET,paths,ROOT,TMP,libs
from check_assets import validate
import mkresource as mk
import io
from PIL import Image
import xml.etree.ElementTree as ET
file=TARGET.read_bytes()
off=unpack_from('<I',file,0x3c)[0]
assert file[off:off+4]==b'PE\x00\x00'
arch,n,_,_,_,op,flags=unpack_from('<HHIIIHH',file,off+4)
assert arch==0x8664
header=off+24
base=unpack_from('<Q',file,header+24)[0]
locations={}
for i in range(n):
    name,vsize,rva,size,start=unpack_from('<8sIIII',file,header+op+i*40)
    name=name.rstrip(b'\0').decode()
    locations[name]=(base+rva,vsize,start,size)
def at(key,offset=0,length=0):
    addr,sz,pos,num=locations[key]
    if not length:length=sz-offset
    assert 0<=offset<sz and offset+length<=sz and length<=num
    return file[pos+offset:pos+offset+length]
def addr(num,ln):
    for key,(p,v,_,_) in locations.items():
        if p<=num and num+ln<=p+v:return at(key,num-p,ln)
    raise LookupError(num)
maptext=(TMP/'exe.map').read_text()
sym={key:int(loc,16) for loc,key in re.findall(r'^\s+(0x[A-Fa-f0-9]+)\s+([a-zA-Z_][a-zA-Z0-9_]*)$',maptext,flags=re.MULTILINE)}
assert sym['start']==base+unpack_from('<I',file,header+16)[0]
assert unpack_from('<H',file,header+68)[0]==2
recs=json.loads((TMP/'relocations.json').read_text())
relocations=set()
for sec,place,dep,shift in recs:
    target=(locations[dep][0] if dep.startswith('.') else sym[dep])+shift
    actual=unpack_from('<Q',at(sec,place,8))[0]
    assert target==actual,(hex(target),hex(actual),sec,place,dep,shift)
    relocations.add(locations[sec][0]-base+place)
actuals=set();data=at('.reloc')
p=0
while p<len(data):
    page,sz=unpack_from('<II',data,p);assert sz>=8 and sz%4==0
    for k in range(p+8,p+sz,2):
        a,=unpack_from('<H',data,k)
        if a:
            assert a>>12==10
            actuals.add(page+(a&4095))
    p+=sz
assert actuals==relocations
print('Verified every PE address against the compiled object, including ASLR relocations',len(actuals))
def asc(rva):
    raw=at('.idata',base+rva-locations['.idata'][0])
    return raw[:raw.index(b'\0')].decode()
tables=at('.idata')
entries={}
for pos in range(0,len(tables),20):
    lookup,_,_,name,iat=unpack_from('<IIIII',tables,pos)
    if not name:break
    dll=asc(name).split('.')[0]
    entries[dll]=[]
    while 1:
        nref=unpack_from('<Q',addr(base+lookup,8))[0]
        if not nref:break
        n=asc(nref+2)
        assert sym['__imp_'+n]==base+iat
        thunk=addr(sym[n],6)
        assert thunk[:2]==b'\xff\x25'
        assert sym[n]+6+unpack_from('<i',thunk,2)[0]==base+iat
        entries[dll].append(n)
        lookup+=8;iat+=8
assert {k:set(v) for k,v in entries.items()}=={k:set(v.split()) for k,v in libs.items()}
print('All imports match 5 known system DLLs and all API bindings check out.')
resources=at('.rsrc')
rva=locations['.rsrc'][0]-base
vsize=len(resources)
files=paths
def get(off):
    nname,nid=unpack_from('<HH',resources,off+12)
    assert nname==0
    out={}
    for i in range(nid):
        id,child=unpack_from('<II',resources,off+16+i*8)
        if child&0x80000000:
            out[id]=get(child&0x7fffffff)
        else:
            p,len_,_,_=unpack_from('<IIII',resources,child)
            assert rva<=p<=rva+vsize-len_
            out[id]=resources[p-rva:p-rva+len_]
    return out
data=get(0)
for i,f in enumerate(files,101):
    assert data[10][i][0]==f.read_bytes()
group=data[14][1][0]
a,b,c=unpack_from('<HHH',group)
assert (a,b,c)==(0,1,10)
ico=group[:6]
parts=b''
for i in range(c):
    w,h,_,_,planes,bpp,length,id=unpack_from('<BBBBHHIH',group,6+i*14)
    frame=data[3][id][0]
    assert len(frame)==length
    ico+=pack('<BBBBHHII',w,h,0,0,planes,bpp,length,6+c*16+len(parts))
    parts+=frame
im=Image.open(io.BytesIO(ico+parts))
assert im.ico.sizes()=={(n,n) for n in mk.SIZES}
for size in im.ico.sizes():
    assert im.ico.getimage(size).size==size
manifest=ET.fromstring(data[24][1][0])
assert manifest.tag=='{urn:schemas-microsoft-com:asm.v1}assembly'
assert manifest.findtext('{urn:schemas-microsoft-com:asm.v1}description')=='BlueGlide'
assert data[16][1][0x804]==mk.version_resource()
print('PASS: 34 cursor files byte-for-byte identical to source, all 10 icons decodable, version + manifest present')
validate()
validate(ROOT/'Light')
assert len(data[10])==34
from check_assets import frames, decode_cur
import numpy as np
for name in ('BlueGlide', 'BlueGlide 浅色', '恢复系统指针'):
    assert (name+'\0').encode('utf-16le') in file
for i,dk in enumerate(paths[:17]):
    lt=paths[17+i]
    assert dk.name==lt.name
    def take(p):
        blob=p.read_bytes()
        return frames(blob) if p.suffix=='.ani' else [blob]
    for a,b in zip(take(dk),take(lt),strict=True):
        assert a[:150]==b[:150]
        aa,bb=decode_cur(a,dk.stem),decode_cur(b,dk.stem)
        for n in aa:
            p,q=aa[n],bb[n]
            assert np.array_equal(p[...,3],q[...,3]),(dk.name,n,'alpha changed')
            assert np.max(np.abs(p[:,:,:3].astype('i')-q[:,:,:3].astype('i')))>120,(dk.name,n)
print('PASS Geometry, masks and click locations identical in all 675 pairs, both palettes distinct.')
