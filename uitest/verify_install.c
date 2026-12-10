#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "../app/install.c"
static int strEq(Str a,Str b){
    while(*a && *a==*b) { a++; b++; }
    return *a==*b;
}
static HKEY settings=(HKEY)1, backups=(HKEY)2, schemes=(HKEY)3;
typedef struct {
    HKEY key;
    WCHAR name[40];
    DWORD type, size;
    BYTE bytes[70000];
} MockValue;
MockValue values[80];
int failWrite=-1, fileVersion=1, tmpCount=0, noRefresh=0, failMove=-1, lastError=0;
static MockValue *find(HKEY key, Str name, int create){
    for(int i=0;i<80;i++) if(values[i].key==key && strEq(values[i].name,name)) return &values[i];
    if(create) for(int i=0;i<80;i++) if(!values[i].key){ values[i].key=key; instCopy(values[i].name,name); return &values[i]; }
    return 0;
}
static int writes=0, missingDefault=0, backupOpens=0;
static int resolveKey(HKEY key,Str n,HKEY *out){
    if(key==INST_HKCU && strEq(n,L"Control Panel\\Cursors")) *out=settings;
    else if(key==INST_HKCU && strEq(n,L"Software\\CodexBlue\\Size80")) { backupOpens++; *out=backups; }
    else if(key==settings && strEq(n,L"Schemes")) *out=schemes;
    else abort();
    return 0;
}
int RegCreateKeyExW(HKEY key,Str n,DWORD a,WCHAR *b,DWORD c,DWORD d,void *e,HKEY *out,DWORD *f){
    writes++;return resolveKey(key,n,out);
}
int RegOpenKeyExW(HKEY k,Str n,DWORD a,DWORD b,HKEY *out){ assert(b==1);return resolveKey(k,n,out);}
int RegCloseKey(HKEY key){ return 0; }
int RegQueryValueExW(HKEY key,Str n,DWORD *a,DWORD *kind,BYTE *buf,DWORD *size){
    MockValue *v=find(key,n,0); if(!v) return 2;
    if(v->size>*size) return 234;
    memcpy(buf,v->bytes,v->size); *size=v->size; *kind=v->type; return 0;
}
int RegSetValueExW(HKEY key,Str n,DWORD a,DWORD kind,const BYTE *buf,DWORD size){
    writes++; if(--failWrite==0) return 5;
    MockValue *v=find(key,n,1); assert(size<=sizeof v->bytes);
    memcpy(v->bytes,buf,size); v->size=size; v->type=kind; return 0;
}
int RegDeleteValueW(HKEY key,Str n) {
    writes++; MockValue *v=find(key,n,0); if(!v) return 2;
    v->key=0; return 0;
}
int SHGetFolderPathW(HANDLE a,int b,HANDLE c,DWORD d,WCHAR *out){ if(b&0x8000) writes++; instCopy(out,L"C:\\Users\\用户\\AppData\\Local"); return 0;}
int CreateDirectoryW(Str dir,void *a){ writes++; return 1; }
DWORD GetLastError(void){ return lastError; }
typedef struct { WCHAR path[260]; BYTE val; } MockFile;
MockFile files[100];
static MockFile *lookup(Str path,int create) {
    for(int i=0;i<100;i++) if(strEq(files[i].path,path)) return &files[i];
    if(create) for(int i=0;i<100;i++) if(!files[i].path[0]) {instCopy(files[i].path,path); return &files[i];}
    return 0;
}
DWORD ExpandEnvironmentStringsW(Str src,WCHAR *dest,DWORD capacity){
    assert(capacity==260 && !memcmp(src,L"%SystemRoot%\\",13*sizeof(WCHAR)));
    WCHAR *end=instCopy(dest,L"D:\\Windows");
    return (DWORD)(instCopy(end,src+12)-dest+1);
}
DWORD GetFileAttributesW(Str path){
    if(path[0]==L'D'){
        assert(!memcmp(path,L"D:\\Windows\\cursors\\",19*sizeof(WCHAR)));
        if(!missingDefault || !strEq(path,L"D:\\Windows\\cursors\\aero_busy.ani")) return 0x80;
    }
    if(lookup(path,0)) return 0x80;
    lastError=2; return -1;
}
DWORD GetTempFileNameW(Str d,Str p,DWORD n,WCHAR *out){
    out[0]='~'; out[1]=0x300+(++tmpCount); out[2]=0; lookup(out,1); return tmpCount;
}
HANDLE CreateFileW(Str path,DWORD a,DWORD b,void *c,DWORD d,DWORD e,HANDLE f){ return lookup(path,1); }
int WriteFile(HANDLE h,const void *buf,DWORD len,DWORD *written,void *o){
    ((MockFile*)h)->val=*((BYTE*)buf); *written=len; return 1;
}
int CopyFileW(Str from,Str to,int a){ lookup(to,1)->val=lookup(from,0)->val; return 1; }
int MoveFileExW(Str from,Str to,DWORD flags){
    if(--failMove==0) return 0;
    CopyFileW(from,to,0); return DeleteFileW(from);
}
int DeleteFileW(Str p){ MockFile *f=lookup(p,0); if(!f) return 0; f->path[0]=0; return 1; }
int CloseHandle(HANDLE h){ return 1; }
HANDLE CreateMutexW(void *a,int b,Str s){ lastError=0; return (HANDLE)1; }
int SystemParametersInfoW(DWORD a,DWORD b,void *c,DWORD d){ assert(a==0x57); return !noRefresh; }
const BYTE *getAsset(int i,DWORD *size){ static BYTE b; assert(i>=0 && i<34); b=fileVersion*40+i; *size=1; return &b; }
static void checkActive(int theme){
    int before=writes;
    assert(currentTheme()==theme);
    assert(writes==before);
}
static void checkBoth(int dark,int light,int active){
    int count=0;
    for(int i=0;i<100;i++) if(files[i].path[0]) count++;
    assert(count==(dark?17:0)+(light?17:0));
    for(int t=0;t<2;t++) {
        int version=t?light:dark;
        if(!version) continue;
        for(int i=0;i<17;i++){
            WCHAR exp[260];
            WCHAR *p=instCopy(exp,L"C:\\Users\\用户\\AppData\\Local\\CodexBlue\\");
            p=instCopy(p,t?L"Size80Light\\":L"Size80\\");
            p=instCopy(p,instRoles[i]);
            instCopy(p,(i==2||i==3)?L".ani":L".cur");
            assert(lookup(exp,0) && lookup(exp,0)->val==version*40+t*17+i);
            if(t==active) {
                MockValue *v=find(settings,instRoles[i],0);
                assert(v && v->type==2 && strEq((Str)v->bytes,exp));
            }
        }
    }
    checkActive(active);
}
static void checkFiles(int version){ checkBoth(version,0,version?0:-1); }
static int hasBackup(void){ return instReadBackup(backups)==1; }
static void checkBackup(const instSnapshot *old,DWORD olen){
    assert(hasBackup());
    MockValue *b=find(backups,instBackup,0);
    assert(b && b->size==olen && !memcmp(old,b->bytes,olen));
}
static void checkDefaults(void){
    static const Str names[]={
        L"arrow.cur",L"helpsel.cur",L"working.ani",L"busy.ani",L"",L"",
        L"pen.cur",L"unavail.cur",L"ns.cur",L"ew.cur",L"nwse.cur",L"nesw.cur",
        L"move.cur",L"up.cur",L"link.cur",L"pin.cur",L"person.cur"
    };
    for(int i=0;i<17;i++){
        WCHAR expected[260]={0};
        if(*names[i]) instCopy(instCopy(expected,L"%SystemRoot%\\cursors\\aero_"),names[i]);
        MockValue *v=find(settings,instRoles[i],0);
        assert(v && v->type==2 && strEq((Str)v->bytes,expected));
    }
    MockValue *name=find(settings,L"",0), *source=find(settings,L"Scheme Source",0);
    DWORD system=2;
    assert(name && name->type==1 && strEq((Str)name->bytes,L"Windows Aero"));
    assert(source && source->type==4 && source->size==4 && !memcmp(source->bytes,&system,4));
    checkActive(-1);
}
int main(){
    checkActive(-1);
    assert(!hasBackup()); assert(!writes);
    assert(applyScheme(-1) && applyScheme(2)); assert(!writes);
    missingDefault=1;
    assert(restoreScheme() && !writes);
    missingDefault=0;
    assert(!restoreScheme() && !backupOpens && !hasBackup()); checkDefaults();
    // Start with a sparse third-party scheme to exercise rollback of absent values.
    memset(values,0,sizeof values);
    instSetString(settings,L"Arrow",1,L"c:\\users\\用户\\appdata\\local\\codexblue\\size80light\\arrow.cur");
    checkActive(1);
    instSetString(settings,L"Arrow",1,L"C:\\Users\\用户\\AppData\\Local\\CodexBlue\\Size80\\Arrow.cur.old");
    checkActive(-1);
    instSetString(settings,L"Arrow",2,L"%SYSTEMROOT%\\Cursors\\custom.cur");
    instSetString(settings,L"",1,L"蓝色");
    instSetString(schemes,L"BlueGlide",1,L"third-party");
    instSnapshot old={0}; DWORD olen=instRead(settings,&old);
    instSnapshot now={0};
    for(int i=1;i<=17;i++){
        failMove=i; assert(applyScheme(0));
        assert(!hasBackup()); checkFiles(0);
        assert(instRead(settings,&now)==olen && !memcmp(&old,&now,olen));
    }
    for(int i=1;i<=21;i++){
        failWrite=i; assert(applyScheme(0));
        assert(!hasBackup()); checkFiles(0);
        assert(instRead(settings,&now)==olen && !memcmp(&old,&now,olen));
        assert(!find(schemes,L"BlueGlide (2)",0));
    }
    assert(!applyScheme(0)); checkFiles(1);
    assert(hasBackup()); assert(!instNeedsRefresh);
    assert(strEq((Str)find(settings,L"",0)->bytes,L"BlueGlide (2)"));
    assert(strEq((Str)find(schemes,L"BlueGlide",0)->bytes,L"third-party"));
    assert(strEq((Str)find(schemes,L"BlueGlide (2)",0)->bytes,instList));
    instSnapshot active={0}; DWORD alen=instRead(settings,&active);
    fileVersion=2;
    for(int i=1;i<=17;i++){
        failMove=i; assert(applyScheme(0));
        assert(hasBackup()); checkFiles(1);
        assert(instRead(settings,&now)==alen && !memcmp(&active,&now,alen));
    }
    for(int i=1;i<=19;i++){
        failWrite=i; assert(applyScheme(0));
        assert(hasBackup()); checkFiles(1);
        assert(instRead(settings,&now)==alen && !memcmp(&active,&now,alen));
    }
    noRefresh=1;
    assert(!applyScheme(0)); checkFiles(2); assert(hasBackup()); assert(instNeedsRefresh);
    noRefresh=0;
    int opens=backupOpens;
    for(int i=1;i<=19;i++){
        failWrite=i; assert(restoreScheme()); checkBackup(&old,olen);
        assert(instRead(settings,&now)==alen && !memcmp(&active,&now,alen));
    }
    assert(!restoreScheme() && !instNeedsRefresh); checkDefaults(); checkBackup(&old,olen);
    assert(backupOpens==opens);
    instSetString(settings,L"Arrow",2,L"C:\\Users\\用户\\AppData\\Local\\CodexBlue\\Small\\Arrow.cur");
    instSetString(settings,L"",1,L"Codex Blue 小号");
    instSetString(schemes,L"Codex Blue 小号",1,L"Small path list");
    instSetString(schemes,L"Codex Blue",1,L"standard path list");
    assert(!applyScheme(0)); checkFiles(2);
    assert(!restoreScheme()); checkDefaults(); checkBackup(&old,olen);
    assert(strEq((Str)find(schemes,L"Codex Blue 小号",0)->bytes,L"Small path list"));
    assert(strEq((Str)find(schemes,L"Codex Blue",0)->bytes,L"standard path list"));
    // A compatible prior version already saved our source and set dark.
    assert(!applyScheme(0)); checkBoth(2,0,0); checkBackup(&old,olen);
    instSetString(schemes,L"BlueGlide 浅色",1,L"third-party light");
    fileVersion=3;
    for(int i=1;i<=17;i++) {
        failMove=i; assert(applyScheme(1));
        checkBoth(2,0,0); checkBackup(&old,olen);
    }
    for(int i=1;i<=20;i++) {
        failWrite=i; assert(applyScheme(1));
        checkBoth(2,0,0); checkBackup(&old,olen);
        assert(!find(schemes,L"BlueGlide 浅色 (2)",0));
    }
    assert(!applyScheme(1)); checkBoth(2,3,1); checkBackup(&old,olen);
    assert(strEq((Str)find(settings,L"",0)->bytes,L"BlueGlide 浅色 (2)"));
    assert(strEq((Str)find(schemes,L"BlueGlide 浅色",0)->bytes,L"third-party light"));
    assert(strEq((Str)find(schemes,L"BlueGlide 浅色 (2)",0)->bytes,instList));
    assert(!applyScheme(1)); checkBoth(2,3,1); checkBackup(&old,olen);
    fileVersion=4;
    for(int i=1;i<=19;i++) {
        failWrite=i; assert(applyScheme(0));
        checkBoth(2,3,1); checkBackup(&old,olen);
    }
    assert(!applyScheme(0)); checkBoth(4,3,0); checkBackup(&old,olen);
    assert(!applyScheme(1)); checkBoth(4,4,1); checkBackup(&old,olen);
    assert(!restoreScheme()); checkBoth(4,4,-1); checkDefaults(); checkBackup(&old,olen);
    // Light can also be the very first application.
    assert(!RegDeleteValueW(backups,instBackup));
    olen=instRead(settings,&old);
    assert(!applyScheme(1)); checkBoth(4,4,1); checkBackup(&old,olen);
    assert(!applyScheme(0)); checkBoth(4,4,0); checkBackup(&old,olen);
    assert(!restoreScheme()); checkBoth(4,4,-1); checkDefaults(); checkBackup(&old,olen);
    assert(instRead(settings,&now)==olen && !memcmp(&old,&now,olen));
    assert(!applyScheme(0)); find(backups,instBackup,0)->bytes[0]=0; assert(!hasBackup());
    assert(!restoreScheme()); checkDefaults(); assert(!hasBackup());
    assert(applyScheme(0)); assert(applyScheme(1));
    puts("PASS: Windows defaults with missing, valid or corrupt backup, missing system file, rollback, 34 assets, theme switching and collisions.");
    return 0;
}
