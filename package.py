from pathlib import Path
from struct import pack,unpack_from,pack_into
import subprocess,os,sys,hashlib
ROOT=Path(__file__).resolve().parent
os.chdir(ROOT)
TMP=ROOT/'build'
TMP.mkdir(exist_ok=True)
TARGET=ROOT/'BlueGlide.exe'
roles="Arrow Help AppStarting Wait Crosshair IBeam NWPen No SizeNS SizeWE SizeNWSE SizeNESW SizeAll UpArrow Hand Pin Person".split()
paths=[ROOT/folder/(k+('.ani' if k in ('Wait','AppStarting') else '.cur')) for folder in ('Cursors','Light') for k in roles]
libs={
  'KERNEL32':'CloseHandle CopyFileW CreateDirectoryW CreateFileW CreateMutexW DeleteFileW ExitProcess ExpandEnvironmentStringsW FindResourceW GetFileAttributesW GetLastError GetModuleHandleW GetTempFileNameW GetTickCount LoadResource LockResource MoveFileExW SizeofResource WriteFile',
  'SHELL32':'SHGetFolderPathW',
  'USER32':'AdjustWindowRectEx BeginPaint CreateIconFromResourceEx CreateWindowExW DefWindowProcW DestroyCursor DestroyIcon DestroyWindow DispatchMessageW DrawFocusRect DrawIconEx DrawTextW EndPaint FillRect GetCursorPos GetDC GetFocus GetForegroundWindow GetMessageW GetSystemMetrics InvalidateRect IsIconic IsWindowVisible KillTimer LoadCursorW LoadIconW MessageBoxW PostQuitMessage RegisterClassExW ReleaseDC ScreenToClient SendMessageW SetCursor SetFocus SetTimer ShowWindow SystemParametersInfoW TranslateMessage UpdateWindow WindowFromPoint',
  'GDI32':'BitBlt CreateCompatibleBitmap CreateCompatibleDC CreateFontW CreatePen CreateSolidBrush DeleteDC DeleteObject GetDeviceCaps RoundRect SelectObject SetBkMode SetTextColor',
  'ADVAPI32':'RegCloseKey RegCreateKeyExW RegDeleteValueW RegOpenKeyExW RegQueryValueExW RegSetValueExW',
}
def run(*args):
    subprocess.run(args,check=True,cwd=TMP)
def import_libs():
    result=[]
    for dll,syms in libs.items():
        syms=syms.split()
        name='lib'+dll+'.a'
        (TMP/'imports.def').write_text('LIBRARY '+dll+'.dll\nEXPORTS\n'+'\n'.join(syms)+'\n')
        (TMP/'exports.s').write_text('.text\n'+''.join('.global '+n+'\n'+n+':\n' for n in syms)+'ret\n')
        run('as','exports.s','-o','exports.o')
        run('objcopy','-O','pe-x86-64','exports.o','exports.obj')
        run('ld','-mi386pep','--dll','--no-insert-timestamp','-e','0','--out-implib',name,'imports.def','exports.obj','-o','import-stub.dll')
        (TMP/'import-stub.dll').unlink()
        result.append(name)
    return result

def process_object(raw):
    # Convert GCC ELF64 RELA relocations into COFF AMD64_ADDR64 relocations.
    # Combined C object has four sections, absolute references and no runtime.
    assert raw[:6]==b'\x7fELF\x02\x01'
    pos=unpack_from('<Q',raw,40)[0]
    entsz,count,strings=unpack_from('<HHH',raw,58)
    sec=[unpack_from('<IIQQQQIIQQ',raw,pos+i*entsz) for i in range(count)]
    def block(i):
        start,n=sec[i][4:6];return raw[start:start+n]
    def cstr(buf,off):
        return buf[off:buf.index(0,off)].decode('ascii')
    sect={cstr(block(strings),info[0]):i for i,info in enumerate(sec)}
    table=sect['.symtab']
    symtab=block(table);strtab=block(sec[table][6])
    symbols=[unpack_from('<IBBHQQ',symtab,p) for p in range(0,len(symtab),24)]
    target={'.text':('.text',0x60600020),'.rodata':('.rdata',0x40600040),'.data':('.data',0xc0600040),'.bss':('.bss',0xc0600080)}
    sections={sect[n]:idx for idx,n in enumerate(target)}
    assert all(i in sections for i,s in enumerate(sec) if s[2]&2 and s[5])
    names=bytearray(4);rows=[]
    def add(name,val,num,public):
        symname=name.encode('ascii')
        if len(symname)>8:
            ix=len(names);names.extend(symname+b'\0');symname=pack('<II',0,ix)
        rows.append(pack('<8sIhHBB',symname,val,num,0,2 if public else 3,0))
        return len(rows)-1
    for idx,(new,_) in enumerate(target.values()):add(new,0,idx+1,False)
    ext={}
    for num,(name,info,vis,idx,val,size) in enumerate(symbols):
        name=cstr(strtab,name)
        if not idx and name:ext[num]=add(name,0,0,True)
        elif name=='start':add(name,val,sections[idx]+1,True)
    blob=bytearray(20+40*len(target))
    recs=[]
    for n,(new,flags) in target.items():
        i=sect[n]
        data=bytearray(block(i)) if sec[i][1]!=8 else bytearray()
        nr=0
        rel=bytearray()
        if '.rela'+n in sect:
            reloc=block(sect['.rela'+n])
            for j in range(0,len(reloc),24):
                place,info,addend=unpack_from('<QQq',reloc,j)
                assert info&0xffffffff==1
                sym=info>>32
                name,_,_,index,value,_=symbols[sym]
                assert data[place:place+8]==bytes(8)
                pack_into('<Q',data,place,(value+addend)%(1<<64))
                dep=sections[index] if index else ext[sym]
                rel+=pack('<IIH',place,dep,1)
                recs.append((new,place,target[[k for k in target if sect[k]==index][0]][0] if index else cstr(strtab,name),value+addend))
                nr+=1
        pos=len(blob);blob.extend(data)
        rpos=len(blob);blob.extend(rel)
        pack_into('<8sIIIIIIHHI',blob,20+40*sections[i],new.encode(),0,0,sec[i][5],pos if data else 0,rpos if nr else 0,0,nr,0,flags)
    pack_into('<HHIIIHH',blob,0,0x8664,len(target),0,len(blob),len(rows),0,0)
    pack_into('<I',names,0,len(names))
    import json
    (TMP/'relocations.json').write_text(json.dumps(recs))
    return bytes(blob)+b''.join(rows)+bytes(names)

def main():
    opts='-c -Os -Wall -Wextra -Werror -Wstack-usage=2048 -mabi=ms -fshort-wchar -mno-red-zone -fno-stack-protector -ffreestanding -fno-builtin -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-ident -fno-pic -fno-pie -mcmodel=large -mlarge-data-threshold=200000000 -fno-jump-tables -fno-tree-switch-conversion -fno-merge-constants'.split()
    for name in ('ui','install'):
        run('gcc',*opts,'../app/'+name+'.c','-o',name+'.o')
    run('ld','-r','ui.o','install.o','-o','both.o')
    (TMP/'both.obj').write_bytes(process_object((TMP/'both.o').read_bytes()))
    run(sys.executable,'../mkresource.py',*[f'{i}={path}' for i,path in enumerate(paths,101)])
    imports=import_libs()
    run('ld','-mi386pep','--no-insert-timestamp','--subsystem','windows:6.02','--major-os-version','6','--minor-os-version','2','--dynamicbase','--high-entropy-va','--nxcompat','--enable-reloc-section','-e','start','-s','-Map=exe.map','both.obj','../app/resource_windows_amd64.syso',*imports,'-o',TARGET)
    print(TARGET,TARGET.stat().st_size,hashlib.sha256(TARGET.read_bytes()).hexdigest())
if __name__=='__main__':main()
