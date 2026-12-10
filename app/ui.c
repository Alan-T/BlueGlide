/* BlueGlide | Win64 cursor gallery and current-user scheme control. */
typedef __WCHAR_TYPE__ W;
typedef const W *Text;
typedef unsigned int U;
typedef unsigned long long Word;
typedef long long Signed;
typedef void *H;
typedef unsigned char Byte;
typedef struct { int x,y; } Point;
typedef struct { int l,t,r,b; } Rect;
typedef struct { H h; U message; Word wp; Signed lp; U time; Point pt; U priv; } Msg;
typedef struct { H dc; int erase; Rect rc; int restore,inc; Byte reserved[32]; } Paint;
typedef struct { U size,style; Signed (*proc)(H,U,Word,Signed); int cx,wx; H instance,icon,cursor,brush; Text menu,name; H small; } Klass;
typedef struct { U type,id,item,action,state; H control,dc; Rect rc; Word data; } Button;
_Static_assert(sizeof(Klass)==80 && sizeof(Msg)==48 && sizeof(Paint)==72 && sizeof(Button)==64,"win64");
extern H GetModuleHandleW(Text), FindResourceW(H,Text,Text),LoadResource(H,H),LockResource(H);
extern U SizeofResource(H,H),GetLastError(void);
extern H CreateMutexW(void*,int,Text);
extern void ExitProcess(U) __attribute__((noreturn));
extern H LoadIconW(H,Text),LoadCursorW(H,Text),SetCursor(H),GetDC(H),GetFocus(void),SetFocus(H);
extern H CreateIconFromResourceEx(Byte*,U,int,U,int,int,U);
extern int DestroyCursor(H),DestroyIcon(H),DrawIconEx(H,int,int,H,int,int,U,H,U);
extern int GetCursorPos(Point*),ScreenToClient(H,Point*),IsIconic(H),IsWindowEnabled(H),IsWindowVisible(H);
extern H WindowFromPoint(Point),GetForegroundWindow(void);
extern U GetTickCount(void);
extern int SystemParametersInfoW(U,U,void*,U),AdjustWindowRectEx(Rect*,U,int,U);
extern int GetSystemMetrics(int),GetDeviceCaps(H,int),ReleaseDC(H,H);
extern unsigned short RegisterClassExW(const Klass*);
extern H CreateWindowExW(U,Text,Text,U,int,int,int,int,H,H,H,void*);
extern int ShowWindow(H,int), UpdateWindow(H), DestroyWindow(H);
extern int GetMessageW(Msg*,H,U,U),TranslateMessage(const Msg*);
extern Signed DispatchMessageW(const Msg*),DefWindowProcW(H,U,Word,Signed),SendMessageW(H,U,Word,Signed);
extern void PostQuitMessage(int);
extern Word SetTimer(H,Word,U,void*);
extern int KillTimer(H,Word),MessageBoxW(H,Text,Text,U);
extern H BeginPaint(H,Paint*),CreateCompatibleDC(H),CreateCompatibleBitmap(H,int,int);
extern int EndPaint(H,const Paint*),InvalidateRect(H,const Rect*,int),DeleteDC(H),BitBlt(H,int,int,int,int,H,int,int,U);
extern H CreateFontW(int,int,int,int,int,U,U,U,U,U,U,U,U,Text);
extern H CreateSolidBrush(U),SelectObject(H,H),GetStockObject(int),CreatePen(int,int,U);
extern int DeleteObject(H),SetBkMode(H,int),FillRect(H,const Rect*,H),DrawTextW(H,Text,int,Rect*,U),RoundRect(H,int,int,int,int,int,int),DrawFocusRect(H,const Rect*);
extern U SetTextColor(H,U);
extern Text applyScheme(int),restoreScheme(void);
extern int currentTheme(void),instNeedsRefresh;
#define ID(i) ((Text)(Word)(i))
#define RGB(a) ( (((a)&255)<<16) | ((a)&0xff00) | (((a)>>16)&255) )
#define NELEMS 17
#define BG RGB(0xf5f8fc)
#define NIGHT RGB(0x142237)
#define BLUE RGB(0x1768de)
#define FG RGB(0x344963)
static const W title[]=L"BlueGlide";
static const W restoreLabel[]=L"恢复系统指针";
static H module,primary,secondary,darkBtn,lightBtn,headerFont,bodyFont,buttonFont,tipFont;
static H normal,preview[2][NELEMS][30],sample[2][NELEMS][30];
static const Byte *files[2*NELEMS];
static U lengths[2*NELEMS];
static int dpi=96,frame,ready,working,theme,appliedTheme;
#define HEADER (theme ? RGB(0xffffff) : RGB(0x16263c))
#define SURFACE (theme ? RGB(0xf4f8fe) : RGB(0x101c2d))
#define TEXT (theme ? RGB(0x182d48) : RGB(0xf2f7ff))
#define MUTED (theme ? RGB(0x516984) : RGB(0xacc3da))
#define DIVIDER (theme ? RGB(0xdae5f4) : RGB(0x2a405c))
#define SUBTEXT (theme ? RGB(0x304965) : RGB(0xd6e5fa))
static Text status;
static const int order[]={0,14,5,2,3, 1,4,6,7,15,16, 9,8,10,11,12,13};
static Text const names[]={L"正常选择",L"帮助选择",L"后台运行",L"忙碌",L"精确选择",L"文本选择",L"手写",L"不可用",
    L"垂直调整",L"水平调整",L"对角调整 1",L"对角调整 2",L"移动",L"候选选择",L"链接选择",L"位置选择",L"人员选择"};
static int px(int x){return (x*dpi+48)/96;}
static Rect box(int x,int y,int r,int b){Rect a={px(x),px(y),px(r),px(b)};return a;}
static int cx(int i){return i<5 ? 96+132*i : 85+110*((i-5)%6);}
static int cy(int i){return i<5 ? 89 : (i<11 ? 220:346);}
static int animated(int role){return role==2 || role==3;}
static U read32(const Byte *p){return (U)p[0]+((U)p[1]<<8)+((U)p[2]<<16)+((U)p[3]<<24);}
const Byte *getAsset(int index, U *size){
    if(index<0 || index>=2*NELEMS || !size)return 0;
    *size=lengths[index];return files[index];
}
static union { Word alignment; Byte bits[68000]; } scratch;
static H createPic(const Byte *cur,U size,int desired,int draw){
    if(size<150 || read32(cur)!=131072 || cur[4]!=9)return 0;
    const Byte *d=cur+6;
    for(int k=0;k<8 && d[0]<desired;k++)d+=16;
    U bytes=read32(d+8),start=read32(d+12);
    if(bytes<40 || bytes>sizeof scratch.bits-4 || start>size || bytes>size-start)return 0;
    Byte *p=scratch.bits;
    if(!draw)for(int k=0;k<4;k++)p[k]=d[k+4];
    for(U k=0;k<bytes;k++)p[k+(draw?0:4)]=cur[start+k];
    return CreateIconFromResourceEx(p,bytes+(draw?0:4),draw,0x30000,desired,desired,0);
}
static int initImages(void){
    int cursorSize=GetSystemMetrics(13);
    if(cursorSize<16 || cursorSize>128)cursorSize=px(32);
    for(int t=0;t<2;t++) for(int i=0;i<NELEMS;i++){
        int slot=t*NELEMS+i;
        H resource=FindResourceW(module,ID(101+slot),ID(10));
        if(!resource)return 0;
        const Byte *src=files[slot]=LockResource(LoadResource(module,resource));
        U total=lengths[slot]=SizeofResource(module,resource);
        if(!src || total!=(animated(i)?6141368u:204702u))return 0;
        U pos=animated(i)?68:0;
        for(int f=0;f<(animated(i)?30:1);f++){
            U bytes=total;
            if(animated(i)){
                if(total-pos<8 || read32(src+pos)!=0x6e6f6369)return 0;
                bytes=read32(src+pos+4);pos+=8;
                if(bytes!=204702 || bytes>total-pos)return 0;
            }
            preview[t][i][f]=createPic(src+pos,bytes,px(64),1);
            sample[t][i][f]=createPic(src+pos,bytes,cursorSize,0);
            if(!preview[t][i][f] || !sample[t][i][f])return 0;
            pos+=bytes;
        }
        if(pos!=total)return 0;
    }
    return 1;
}
static void fill(H dc,Rect r,U color){
    H b=CreateSolidBrush(color);FillRect(dc,&r,b);DeleteObject(b);
}
static void label(H dc,H font,Text text,Rect rc,U color,U align){
    H old=SelectObject(dc,font);
    SetBkMode(dc,1);SetTextColor(dc,color);
    DrawTextW(dc,text,-1,&rc,align|4|32|2048);
    SelectObject(dc,old);
}
static H newFont(int height,int weight,Text face){
    return CreateFontW(-px(height),0,0,0,weight,0,0,0,1,0,0,5,0,face);
}
static void rounded(H dc,Rect r,U background,U edge,int radius){
    H brush=CreateSolidBrush(background),pen=CreatePen(0,px(1),edge);
    H ob=SelectObject(dc,brush),op=SelectObject(dc,pen);
    RoundRect(dc,r.l,r.t,r.r,r.b,px(radius),px(radius));
    SelectObject(dc,ob);SelectObject(dc,op);DeleteObject(brush);DeleteObject(pen);
}
static void drawButton(Button *b){
    H dc=b->dc;
    Rect r=b->rc;
    int disabled=b->state&4,pressed=b->state&1;
    int picker=b->id==103 || b->id==104;
    fill(dc,r,HEADER);
    int selected=picker && ((b->id==104)==theme);
    int solid=selected || b->id==101;
    U bg=solid?(pressed?RGB(0x1254bc):BLUE):(pressed?DIVIDER:HEADER);
    U fg=solid?RGB(0xffffff):TEXT,edge=solid?bg:(theme?RGB(0xc7d6e8):RGB(0x425a76));
    if(disabled){bg=SURFACE;edge=DIVIDER;fg=theme?RGB(0x8a9bb1):RGB(0x758ba6);}
    rounded(dc,r,bg,edge,picker?18:15);
    if(picker){
        int light=b->id==104;
        Rect circle=box(13,10,27,24);
        rounded(dc,circle,light?RGB(0xf3fcff):RGB(0x152640),light?RGB(0x7ba3cd):RGB(0x94b9e2),14);
        Rect lab=r;lab.l+=px(23);
        label(dc,buttonFont,light?L"浅色":L"深色",lab,fg,1);
    }else{
        label(dc,buttonFont,b->id==101?L"应用方案":restoreLabel,r,fg,1);
    }
    if((b->state&16) && !(b->state&512)){
        Rect focus={r.l+px(5),r.t+px(5),r.r-px(5),r.b-px(5)};
        DrawFocusRect(dc,&focus);
    }
}
static Text hint(void){
    if(appliedTheme==theme)return theme?L"当前已应用浅色指针，可悬停试用。":L"当前已应用深色指针，可悬停试用。";
    return theme?L"正在预览浅色指针，点击「应用方案」生效。":L"正在预览深色指针，点击「应用方案」生效。";
}
static void redraw(H w){
    InvalidateRect(w,0,0);
    InvalidateRect(darkBtn,0,0);InvalidateRect(lightBtn,0,0);
    InvalidateRect(primary,0,0);InvalidateRect(secondary,0,0);
}
static void choose(H w,int light){
    if(working || !ready || theme==light)return;
    theme=light;
    status=hint();
    redraw(w);
}
static void paint(H w){
    Paint ps;
    H dc=BeginPaint(w,&ps);
    int width=px(720),height=px(506);
    H mem=CreateCompatibleDC(dc),bmp=CreateCompatibleBitmap(dc,width,height);
    int buffered=mem && bmp;
    H dest=buffered?mem:dc,old=buffered?SelectObject(mem,bmp):0;
    int partial=ps.rc.t>=px(54) && ps.rc.b<=px(124) && ps.rc.l>=px(450);
    if(!partial){
        fill(dest,box(0,0,720,172),HEADER);
        fill(dest,box(0,172,720,426),SURFACE);
        fill(dest,box(28,299,692,300),DIVIDER);
        label(dest,headerFont,title,box(28,6,455,52),TEXT,0);
        fill(dest,box(0,426,720,506),HEADER);
        fill(dest,box(0,426,720,427),DIVIDER);
        label(dest,bodyFont,status,box(28,439,415,467),TEXT,0);
        label(dest,tipFont,L"「恢复系统指针」会切换到 Windows 自带的默认指针。",box(28,465,415,491),MUTED,0);
    }else fill(dest,ps.rc,HEADER);
    for(int i=0;i<NELEMS;i++){
        int role=order[i],x=cx(i),y=cy(i);
        if(partial && !animated(role))continue;
        DrawIconEx(dest,px(x-32),px(y-32),preview[theme][role][animated(role)?frame:0],px(64),px(64),0,0,3);
        if(!partial)label(dest,bodyFont,names[role],box(x-54,y+31,x+54,y+65),SUBTEXT,1);
    }
    if(buffered){
        Rect a=ps.rc;
        BitBlt(dc,a.l,a.t,a.r-a.l,a.b-a.t,mem,a.l,a.t,0xcc0020);
        SelectObject(mem,old);
    }
    if(bmp)DeleteObject(bmp);
    if(mem)DeleteDC(mem);
    EndPaint(w,&ps);
}
static int hover(H w,int animateOnly){
    Point p;
    if(!GetCursorPos(&p) || (animateOnly && WindowFromPoint(p)!=w) || !ScreenToClient(w,&p))return 0;
    for(int i=0;i<NELEMS;i++){
        int role=order[i];
        if(animateOnly && !animated(role))continue;
        int x=cx(i),y=cy(i);
        if(p.x>=px(x-49) && p.x<px(x+49) && p.y>=px(y-36) && p.y<px(y+65)){
            SetCursor(sample[theme][role][animated(role)?frame:0]);return 1;
        }
    }
    return 0;
}
static void runAction(H w,int apply){
    if(working)return;
    working=1;
    status=apply?L"正在应用指针方案…":L"正在恢复 Windows 默认指针…";
    InvalidateRect(w,0,0); UpdateWindow(w);
    Text error=apply?applyScheme(theme):restoreScheme();
    if(!error)appliedTheme=apply?theme:currentTheme();
    if(error){
        status=L"操作未完成，请查看提示。";
        MessageBoxW(w,error,title,0x10);
    }else if(instNeedsRefresh){
        status=L"设置已保存，重新登录后生效。";
        MessageBoxW(w,L"设置已保存。请保存工作，注销并重新登录 Windows 以刷新指针。",title,0x40);
    }else status=apply?(theme?L"已应用浅色指针，可关闭此窗口。":L"已应用深色指针，可关闭此窗口。"):L"已恢复 Windows 默认指针。";
    working=0;InvalidateRect(w,0,0);
}
static Signed windowProc(H w,U msg,Word wp,Signed lp){
    switch(msg){
        case 0x14:return 1;
        case 0xf: paint(w);return 0;
        case 0x2b: drawButton((Button*)lp);return 1;
        case 0x20:
            if(ready && (H)wp==w && (lp&0xffff)==1){
                if(!hover(w,0))SetCursor(normal);
                return 1;
            }
            break;
        case 0x113:
            if(!IsIconic(w) && IsWindowVisible(w)){
                int next=(GetTickCount()%1000)*30/1000;
                if(frame!=next){
                    frame=next;
                    Rect area=box(457,56,657,122);
                    InvalidateRect(w,&area,0);
                    if(GetForegroundWindow()==w && !working)hover(w,1);
                }
            }return 0;
        case 0x111:
            if(ready && (wp>>16)==0){
                if((H)lp==primary || (H)lp==secondary)runAction(w,(H)lp==primary);
                else if((H)lp==darkBtn || (H)lp==lightBtn)choose(w,(H)lp==lightBtn);
            }
            return 0;
        case 0x10: if(!working)DestroyWindow(w);return 0;
        case 2: ready=0;KillTimer(w,1);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
static void fail(Text text){MessageBoxW(0,text,title,0x10);ExitProcess(1);}
void start(void){
    H singleton=CreateMutexW(0,0,L"Local\\CodexBlue.Cursors.Size80.v1");
    if(!singleton)fail(L"无法初始化指针工具。");
    if(GetLastError()==183){MessageBoxW(0,L"指针工具已打开，请切换到已有窗口。",title,0x40);ExitProcess(0);}
    module=GetModuleHandleW(0);
    H dc=GetDC(0);int d=GetDeviceCaps(dc,88);ReleaseDC(0,dc);
    if(d>=72 && d<=768)dpi=d;
    Rect work={0,0,GetSystemMetrics(0),GetSystemMetrics(1)};
    SystemParametersInfoW(48,0,&work,0);
    while(dpi>72 && (px(756)>work.r-work.l || px(570)>work.b-work.t))dpi-=3;
    normal=LoadCursorW(0,ID(32512));
    if(!initImages())fail(L"无法载入内置的鼠标指针。请检查下载的文件是否完整。");
    headerFont=newFont(24,700,L"Segoe UI");
    bodyFont=newFont(14,400,L"Microsoft YaHei UI");
    tipFont=newFont(12,400,L"Microsoft YaHei UI");
    buttonFont=newFont(14,600,L"Microsoft YaHei UI");
    appliedTheme=currentTheme();
    theme=appliedTheme==1;
    status=hint();
    Klass klass={sizeof(Klass),0,windowProc,0,0,module,LoadIconW(module,ID(1)),normal,0,0,L"BlueGlideSize80Gallery",0};
    if(!RegisterClassExW(&klass))fail(L"无法创建窗口。");
    U style=0x02ca0000;
    Rect r=box(0,0,720,506);
    AdjustWindowRectEx(&r,style,0,0);
    int width=r.r-r.l,height=r.b-r.t;
    H w=CreateWindowExW(0,klass.name,title,style,(work.l+work.r-width)/2,(work.t+work.b-height)/2,width,height,0,0,module,0);
    if(!w)fail(L"无法打开指针工具。");
    primary=CreateWindowExW(0,L"BUTTON",L"应用方案",0x5001000b,px(566),px(445),px(126),px(42),w,(H)101,module,0);
    secondary=CreateWindowExW(0,L"BUTTON",restoreLabel,0x5001000b,px(426),px(445),px(128),px(42),w,(H)102,module,0);
    darkBtn=CreateWindowExW(0,L"BUTTON",L"深色",0x5001000b,px(498),px(12),px(93),px(34),w,(H)103,module,0);
    lightBtn=CreateWindowExW(0,L"BUTTON",L"浅色",0x5001000b,px(599),px(12),px(93),px(34),w,(H)104,module,0);
    if(!primary || !secondary || !darkBtn || !lightBtn)fail(L"无法创建操作按钮。");
    ready=1;
    ShowWindow(w,1);UpdateWindow(w);SetTimer(w,1,30,0);
    Msg m;
    while(GetMessageW(&m,0,0,0)>0){
        if(m.message==0x100){
            if(m.wp==27){DestroyWindow(w);continue;}
            H focused=GetFocus();
            if(m.wp==9){
                SetFocus(focused==darkBtn?lightBtn:focused==lightBtn?primary:focused==primary?secondary:darkBtn);
                continue;
            }
            if(m.wp==37 || m.wp==39){
                int light=m.wp==39;choose(w,light);SetFocus(light?lightBtn:darkBtn);continue;
            }
            if(m.wp==13 && (focused==primary || focused==secondary || focused==lightBtn || focused==darkBtn)){
                if(!(m.lp&(1LL<<30)))SendMessageW(GetFocus(),0xf5,0,0);
                continue;
            }
        }
        TranslateMessage(&m);DispatchMessageW(&m);
    }
    SetCursor(normal);
    for(int t=0;t<2;t++)for(int i=0;i<NELEMS;i++)for(int f=0;f<(animated(i)?30:1);f++){
        DestroyIcon(preview[t][i][f]);DestroyCursor(sample[t][i][f]);
    }
    DeleteObject(headerFont);DeleteObject(bodyFont);DeleteObject(tipFont);DeleteObject(buttonFont);
    ExitProcess(0);
}
