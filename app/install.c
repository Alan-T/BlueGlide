// Win64 per-user cursor installer. No external processes or runtime library.
typedef __WCHAR_TYPE__ WCHAR;
typedef unsigned int DWORD;
typedef unsigned char BYTE;
typedef void *HANDLE;
typedef HANDLE HKEY;
typedef const WCHAR *Str;
#define INST_HKCU ((HKEY)(__INTPTR_TYPE__)-2147483647)
#define INST_MISSING 0xffffffffU
#define INST_MAGIC 0x31424343U

extern const BYTE *getAsset(int, DWORD *);
extern int RegCreateKeyExW(HKEY,Str,DWORD,WCHAR *,DWORD,DWORD,void *,HKEY *,DWORD *);
extern int RegOpenKeyExW(HKEY,Str,DWORD,DWORD,HKEY *);
extern int RegCloseKey(HKEY);
extern int RegQueryValueExW(HKEY,Str,DWORD *,DWORD *,BYTE *,DWORD *);
extern int RegSetValueExW(HKEY,Str,DWORD,DWORD,const BYTE *,DWORD);
extern int RegDeleteValueW(HKEY,Str);
extern int SHGetFolderPathW(HANDLE,int,HANDLE,DWORD,WCHAR *);
extern int CreateDirectoryW(Str,void *);
extern DWORD GetLastError(void);
extern DWORD GetFileAttributesW(Str);
extern DWORD ExpandEnvironmentStringsW(Str,WCHAR *,DWORD);
extern DWORD GetTempFileNameW(Str,Str,DWORD,WCHAR *);
extern HANDLE CreateFileW(Str,DWORD,DWORD,void *,DWORD,DWORD,HANDLE);
extern int WriteFile(HANDLE,const void *,DWORD,DWORD *,void *);
extern int CopyFileW(Str,Str,int);
extern int MoveFileExW(Str,Str,DWORD);
extern int DeleteFileW(Str);
extern int CloseHandle(HANDLE);
extern HANDLE CreateMutexW(void *,int,Str);
extern int SystemParametersInfoW(DWORD,DWORD,void *,DWORD);

int instNeedsRefresh = 0;
static const WCHAR instStore[] = L"Software\\CodexBlue\\Size80";
static const WCHAR instBackup[] = L"PreviousCursors";
static const Str instRoles[19] = {
    L"Arrow", L"Help", L"AppStarting", L"Wait", L"Crosshair", L"IBeam",
    L"NWPen", L"No", L"SizeNS", L"SizeWE", L"SizeNWSE", L"SizeNESW",
    L"SizeAll", L"UpArrow", L"Hand", L"Pin", L"Person", L"Scheme Source", L""
};
// Windows Default (Windows Aero), in instRoles order. Empty paths select
// the built-in precision and text cursors instead of custom cursor files.
static const Str instDefaults[17] = {
    L"%SystemRoot%\\cursors\\aero_arrow.cur", L"%SystemRoot%\\cursors\\aero_helpsel.cur",
    L"%SystemRoot%\\cursors\\aero_working.ani", L"%SystemRoot%\\cursors\\aero_busy.ani",
    L"", L"",
    L"%SystemRoot%\\cursors\\aero_pen.cur", L"%SystemRoot%\\cursors\\aero_unavail.cur",
    L"%SystemRoot%\\cursors\\aero_ns.cur", L"%SystemRoot%\\cursors\\aero_ew.cur",
    L"%SystemRoot%\\cursors\\aero_nwse.cur", L"%SystemRoot%\\cursors\\aero_nesw.cur",
    L"%SystemRoot%\\cursors\\aero_move.cur", L"%SystemRoot%\\cursors\\aero_up.cur",
    L"%SystemRoot%\\cursors\\aero_link.cur", L"%SystemRoot%\\cursors\\aero_pin.cur",
    L"%SystemRoot%\\cursors\\aero_person.cur"
};
static WCHAR instDir[260], instPaths[17][260], instOld[17][260];
static WCHAR instList[17*261], instName[32];

static WCHAR *instCopy(WCHAR *dst, Str src) {
    while ((*dst = *src++)) ++dst;
    return dst;
}

static DWORD instBytes(Str s) {
    Str p = s;
    while (*p) ++p;
    return (DWORD)((p - s + 1) * sizeof(WCHAR));
}

static int instDirectory(Str dir) {
    if (CreateDirectoryW(dir,0)) return 1;
    if (GetLastError() != 183) return 0;
    DWORD flags = GetFileAttributesW(dir);
    return flags != INST_MISSING && (flags & 0x410) == 0x10;
}

static int instThemeDir(WCHAR *dir,int theme,int create) {
    // CSIDL_FLAG_CREATE is deliberately omitted when checking the active theme.
    if (SHGetFolderPathW(0,create?0x801c:0x001c,0,0,dir) != 0 || !dir[0]) return 0;
    WCHAR *end = dir;
    for (; *end; ++end)
        if (*end == L',' || end - dir >= 210) return 0;
    end = instCopy(end,L"\\CodexBlue");
    if (create && !instDirectory(dir)) return 0;
    instCopy(end,theme?L"\\Size80Light":L"\\Size80");
    return !create || instDirectory(dir);
}

int currentTheme(void) {
    HKEY key=0;
    WCHAR arrow[260], expected[260];
    DWORD type=0,n=sizeof(arrow);
    if (RegOpenKeyExW(INST_HKCU,L"Control Panel\\Cursors",0,1,&key)) return -1;
    int err=RegQueryValueExW(key,L"Arrow",0,&type,(BYTE *)arrow,&n);
    RegCloseKey(key);
    if (err || (type!=1 && type!=2) || n>sizeof(arrow)) return -1;
    for (int theme=0; theme<2; theme++) {
        if (!instThemeDir(expected,theme,0)) return -1;
        instCopy(expected+instBytes(expected)/sizeof(WCHAR)-1,L"\\Arrow.cur");
        if (n!=instBytes(expected)) continue;
        DWORD j=0;
        for (; j<n/sizeof(WCHAR); ++j) {
            WCHAR a=arrow[j],b=expected[j];
            if (a>=L'A' && a<=L'Z') a+=32;
            if (b>=L'A' && b<=L'Z') b+=32;
            if (a!=b) break;
        }
        if (j==n/sizeof(WCHAR)) return theme;
    }
    return -1;
}

static int instBuildPaths(int theme) {
    if (!instThemeDir(instDir,theme,1)) return 0;
    WCHAR *list = instList;
    for (int i = 0; i < 17; ++i) {
        WCHAR *p = instCopy(instPaths[i],instDir);
        *p++ = L'\\';
        p = instCopy(p,instRoles[i]);
        instCopy(p,(i==2 || i==3) ? L".ani" : L".cur");
        if (i) *list++ = L',';
        list = instCopy(list,instPaths[i]);
    }
    return 1;
}

// Stage in the destination directory. Retain previous bytes until registry commit.
static int instPutFile(int i,int theme) {
    DWORD len=0, written=0;
    const BYTE *asset = getAsset(theme*17+i,&len);
    WCHAR tmp[260];
    WCHAR *old = instOld[i];
    old[0] = 0;
    if (!asset || !len || !GetTempFileNameW(instDir,L"cbx",0,tmp)) return 0;
    HANDLE f = CreateFileW(tmp,0x40000000,0,0,2,128,0);
    if (f == (HANDLE)(__INTPTR_TYPE__)-1) goto fail;
    int ok = WriteFile(f,asset,len,&written,0);
    if (!CloseHandle(f) || !ok || written != len) goto fail;
    DWORD attrs = GetFileAttributesW(instPaths[i]);
    DWORD flags = 8; // MOVEFILE_WRITE_THROUGH
    if (attrs == INST_MISSING) {
        if (GetLastError() != 2) goto fail;
    } else {
        if ((attrs & 0x411) || !GetTempFileNameW(instDir,L"cbo",0,old)) goto fail;
        if (!CopyFileW(instPaths[i],old,0)) goto oldfail;
        flags |= 1;
    }
    if (MoveFileExW(tmp,instPaths[i],flags)) return 1;
oldfail:
    if (old[0]) DeleteFileW(old);
fail:
    DeleteFileW(tmp);
    return 0;
}

static int instFinishFiles(int count,int rollback) {
    int ok = 1;
    while (count) {
        int i = --count;
        if (instOld[i][0]) {
            if (rollback) {
                if (!MoveFileExW(instOld[i],instPaths[i],9)) ok = 0;
            } else DeleteFileW(instOld[i]);
        } else if (rollback && !DeleteFileW(instPaths[i])) ok = 0;
    }
    return ok;
}

// Store only the 19 touched values, preserving absence, type and unexpanded bytes.
typedef struct {
    DWORD magic, kind[19], size[19];
    BYTE bytes[65536];
} instSnapshot;
#define INST_HEADER ((DWORD)__builtin_offsetof(instSnapshot,bytes))
static instSnapshot instCurrent, instOriginal;

static DWORD instRead(HKEY key,instSnapshot *s) {
    s->magic = INST_MAGIC;
    DWORD used = 0;
    for (int i=0; i<19; ++i) {
        DWORD n = sizeof(s->bytes)-used;
        int err = RegQueryValueExW(key,instRoles[i],0,&s->kind[i],s->bytes+used,&n);
        if (err == 2) {
            s->kind[i] = INST_MISSING;
            n = 0;
        } else if (err || s->kind[i] == INST_MISSING || n > sizeof(s->bytes)-used) return 0;
        s->size[i] = n;
        used += n;
    }
    return INST_HEADER+used;
}

static int instReadBackup(HKEY store) {
    DWORD kind, n = sizeof(instOriginal);
    int err = RegQueryValueExW(store,instBackup,0,&kind,(BYTE *)&instOriginal,&n);
    if (err == 2) return 0;
    if (err || kind != 3 || n < INST_HEADER || n > sizeof(instOriginal) ||
        instOriginal.magic != INST_MAGIC) return -1;
    n -= INST_HEADER;
    for (int i=0; i<19; ++i) {
        DWORD len = instOriginal.size[i];
        if (len > n || (instOriginal.kind[i] == INST_MISSING && len)) return -1;
        n -= len;
    }
    return n == 0 ? 1 : -1;
}

static int instWriteSnapshot(HKEY key,const instSnapshot *s) {
    int ok = 1;
    DWORD off = 0;
    for (int i=0; i<19; ++i) {
        if (s->kind[i] == INST_MISSING) {
            int err = RegDeleteValueW(key,instRoles[i]);
            if (err && err != 2) ok = 0;
        } else if (RegSetValueExW(key,instRoles[i],0,s->kind[i],s->bytes+off,s->size[i])) ok = 0;
        off += s->size[i];
    }
    return ok;
}

static int instSetString(HKEY key,Str name,DWORD type,Str value) {
    return RegSetValueExW(key,name,0,type,(const BYTE *)value,instBytes(value)) == 0;
}

// 1 new name, 2 already registered, 0 error. Never replace a different named scheme.
static int instSchemeName(HKEY schemes,int theme) {
    static BYTE data[sizeof(instList)];
    for (int i=1; i<=99; ++i) {
        WCHAR *p = instCopy(instName,theme?L"BlueGlide 浅色":L"BlueGlide");
        if (i>1) {
            p = instCopy(p,L" (");
            if (i>=10) *p++ = L'0'+i/10;
            *p++ = L'0'+i%10;
            instCopy(p,L")");
        }
        DWORD kind, n = sizeof(data);
        int err = RegQueryValueExW(schemes,instName,0,&kind,data,&n);
        if (err==2) return 1;
        if (err==234) continue;
        if (err) return 0;
        if ((kind==1 || kind==2) && n==instBytes(instList)) {
            DWORD j=0;
            while (j<n && data[j]==((const BYTE *)instList)[j]) ++j;
            if (j==n) return 2;
        }
    }
    return 0;
}

static int instDefaultsAvailable(void) {
    WCHAR path[260];
    for (int i=0; i<17; ++i) {
        if (!*instDefaults[i]) continue;
        DWORD n = ExpandEnvironmentStringsW(instDefaults[i],path,260);
        if (!n || n>260) return 0;
        DWORD attrs = GetFileAttributesW(path);
        if (attrs==INST_MISSING || (attrs&0x10)) return 0;
    }
    return 1;
}

static int instSetActive(HKEY key,int restore) {
    for (int i=0; i<17; ++i)
        if (!instSetString(key,instRoles[i],2,restore?instDefaults[i]:instPaths[i])) return 0;
    DWORD source = restore ? 2 : 1; // System scheme or current-user scheme.
    return !RegSetValueExW(key,instRoles[17],0,4,(const BYTE *)&source,4)
        && instSetString(key,L"",1,restore?L"Windows Aero":instName);
}

static Str instRun(int restore,int theme) {
    instNeedsRefresh = 0;
    if (theme!=0 && theme!=1) return L"请选择深色或浅色指针。";
    HANDLE lock = CreateMutexW(0,0,L"Local\\CodexBlue.Cursors.Apply");
    if (!lock || GetLastError()==183) {
        if (lock) CloseHandle(lock);
        return L"无法开始操作，请关闭其他指针安装窗口后重试。";
    }
    HKEY key=0, store=0, schemes=0;
    int files=0, added=0, saved=0, changed=0;
    Str error = L"无法访问当前用户的鼠标设置，请检查系统权限。";
    if (restore && !instDefaultsAvailable()) {
        error = L"找不到完整的 Windows 默认指针文件，未更改当前方案。";
        goto done;
    }
    if (RegCreateKeyExW(INST_HKCU,L"Control Panel\\Cursors",0,0,0,3,0,&key,0)) goto done;
    DWORD size = instRead(key,&instCurrent);
    if (!size) {
        error = L"无法读取当前指针设置，本次未更改方案。";
        goto done;
    }
    if (restore) {
        error = L"未能恢复 Windows 默认指针，请检查当前用户的设置权限。";
    } else {
        if (RegCreateKeyExW(INST_HKCU,instStore,0,0,0,3,0,&store,0)) goto done;
        int backup = instReadBackup(store);
        if (backup<0) {
            error = L"无法读取指针备份。为保护原设置，操作已停止。";
            goto done;
        }
        if (!instBuildPaths(theme)) {
            error = L"无法创建指针目录，请检查本地应用数据路径及写入权限。";
            goto done;
        }
        if (RegCreateKeyExW(key,L"Schemes",0,0,0,3,0,&schemes,0)) goto done;
        int name = instSchemeName(schemes,theme);
        if (!name) goto done;
        error = L"无法写入指针文件，请检查磁盘空间和目录权限。";
        while (files<17) {
            if (!instPutFile(files,theme)) goto done;
            ++files;
        }
        if (!backup) {
            error = L"无法保存当前指针备份，未切换方案。";
            if (RegSetValueExW(store,instBackup,0,3,(BYTE *)&instCurrent,size)) goto done;
            saved=1;
        }
        error = L"无法应用指针方案，请检查当前用户的设置权限。";
        if (name==1) {
            if (!instSetString(schemes,instName,1,instList)) goto done;
            added=1;
        }
    }
    changed=1;
    if (!instSetActive(key,restore)) goto done;
    error=0;
done:
    if (error) {
        int ok = !changed || instWriteSnapshot(key,&instCurrent);
        if (added && RegDeleteValueW(schemes,instName)) ok=0;
        if (!instFinishFiles(files,1)) ok=0;
        if (ok && saved && RegDeleteValueW(store,instBackup)) ok=0;
        if (!ok) error=L"操作失败，未能完整回退。请检查鼠标属性中的指针方案。";
    } else instFinishFiles(files,0);
    if (schemes) RegCloseKey(schemes);
    if (store) RegCloseKey(store);
    if (key) RegCloseKey(key);
    if (!error) instNeedsRefresh = !SystemParametersInfoW(0x57,0,0,0);
    CloseHandle(lock);
    return error;
}
Str applyScheme(int theme) { return instRun(0,theme); }
Str restoreScheme(void) { return instRun(1,0); }
