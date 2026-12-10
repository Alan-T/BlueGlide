#include <stdio.h>
#include <stdint.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include "../app/ui.c"

#define WIN ((H)0x1000)
#define DC ((H)0x1001)
#define OBJ ((H)0x1002)
#define DEFAULT ((H)0x1003)
static int dpispec, cursorSize, picNo, totalPics, draws, nlabels, buttons, destroyed, backup, applied, restored, needErr, dialogs,tick,quit, firstcall,closed;
static H current,foc;
static Point pt;
static Rect damage;
static jmp_buf stop;
static int initialChoice=-1, currentChoice=-1, initialBackup, lastApplied=-2;
static int seenID[34],destroyedPics[301],hoverCount;
static H expectedImages[2][17][30][2];
static Byte *data[34];
static U sizes[34];
static int curRole;
static char *filenames[]={"Arrow.cur","Help.cur","AppStarting.ani","Wait.ani","Crosshair.cur","IBeam.cur","NWPen.cur","No.cur","SizeNS.cur","SizeWE.cur","SizeNWSE.cur","SizeNESW.cur","SizeAll.cur","UpArrow.cur","Hand.cur","Pin.cur","Person.cur"};
static void resources(void){
    for (int i=0;i<34;i++) {
        char path[200];
        snprintf(path,200,"../%s/%s",i<17?"Cursors":"Light",filenames[i%17]);
        FILE *fp=fopen(path,"rb");assert(fp);
        fseek(fp,0,SEEK_END);sizes[i]=ftell(fp);rewind(fp);
        data[i]=malloc(sizes[i]);assert(fread(data[i],1,sizes[i],fp)==sizes[i]);fclose(fp);
    }
}
H FindResourceW(H m,Text id,Text kind){
    assert(kind==ID(10));curRole=(int)(Word)id-101;
    assert(curRole>=0&&curRole<34);assert(!seenID[curRole]++);picNo=0;return data[curRole];
}
H LoadResource(H m,H r){return r;}
H LockResource(H r){return r;}
U SizeofResource(H m,H r){return sizes[curRole];}
H CreateIconFromResourceEx(Byte *img,U len,int isIcon,U version,int x,int y,U flags){
    assert((((uintptr_t)img)&3)==0);
    assert(isIcon==!(picNo&1));assert(version==0x30000&&flags==0);
    assert(x==y && x==(isIcon?px(64):cursorSize));
    int role=curRole%17, t=curRole/17;
    int isAni = role==2||role==3;
    assert(picNo>=0 && picNo<(isAni?60:2));
    const Byte *cur=data[curRole]+(isAni?76+(picNo/2)*204710:0);
    int k=0;while(k<8&&cur[6+16*k]<x)k++;
    const Byte *entry=cur+6+16*k;
    U n=entry[0];U extra=isIcon?0:4;
    assert(len==40+4*n*n+4*((n+31)/32)*n+extra);
    assert(!memcmp(img,entry+4,extra));
    assert(!memcmp(img+extra,cur+read32(entry+12),len-extra));
    assert(read32(img+extra)==40&&read32(img+extra+4)==n&&read32(img+extra+8)==n*2);
    H h=(H)(Word)(0x3000+(++totalPics));
    expectedImages[t][role][picNo/2][!isIcon]=h;
    picNo++;
    return h;
}
static int dispose(H o, int icon){
    Word n=(Word)o-0x3000;
    assert(n>=1 && n<=300 && (n%2)==(Word)icon && destroyedPics[n]==0);
    destroyedPics[n]++;destroyed++;return 1;
}
int DestroyCursor(H o){return dispose(o,0);}
int DestroyIcon(H o){return dispose(o,1);}
int DrawIconEx(H dc,int x,int y,H o,int w,int h,U step,H brush,U flags){
    assert(o && dc && flags==3 && w==px(64) && h==w && x>=0 && y>=0 && x+w<=px(720) && y+h<=px(426));
    int found=0;for(int i=0;i<17;i++) if(x==px(cx(i)-32)&&y==px(cy(i)-32)){int role=order[i];assert(o==expectedImages[theme][role][animated(role)?frame:0][0]);found++;}
    assert(found==1);draws++;return 1;
}
int GetSystemMetrics(int id){return id==13?cursorSize:id==0?3840:2160;}
H GetModuleHandleW(Text s){return OBJ;}
U GetLastError(void){return 0;}
H CreateMutexW(void*a,int b,Text c){return OBJ;}
void ExitProcess(U n){assert(n==0);longjmp(stop,1);}
H LoadIconW(H a,Text b){return OBJ;}
H LoadCursorW(H a,Text b){return DEFAULT;}
H SetCursor(H c){H prev=current;current=c;return prev;}
H GetDC(H w){return DC;}
H GetFocus(void){return foc;}
H SetFocus(H w){H old=foc;foc=w;return old;}
int GetCursorPos(Point*p){*p=pt;return 1;}
int ScreenToClient(H w,Point*p){return 1;}
int IsIconic(H w){return 0;}
int IsWindowVisible(H w){return 1;}
H WindowFromPoint(Point p){return WIN;}
H GetForegroundWindow(void){return WIN;}
U GetTickCount(void){return tick;}
int SystemParametersInfoW(U a,U b,void*c,U d){return 1;}
int AdjustWindowRectEx(Rect*r,U a,int b,U c){return 1;}
int GetDeviceCaps(H dc,int id){return dpispec;}
int ReleaseDC(H a,H b){return 1;}
unsigned short RegisterClassExW(const Klass*k){assert(k->proc==windowProc);return 1;}
H CreateWindowExW(U a,Text b,Text c,U d,int x,int y,int w,int h,H owner,H id,H mod,void*p){
    if(!owner){assert(w==px(720)&&h==px(506));return WIN;}
    assert(x+w<=px(720)&&y+h<=px(506)&&owner==WIN);
    if(id==(H)102)assert(!(d&0x08000000)); // WS_DISABLED
    return id;
}
int ShowWindow(H w,int a){damage=box(0,0,720,506);return 1;}
int UpdateWindow(H w){windowProc(w,0xf,0,0);return 1;}
int DestroyWindow(H w){closed++;windowProc(w,2,0,0);return 1;}
int TranslateMessage(const Msg*m){return 0;}
Signed DispatchMessageW(const Msg*m){return 0;}
Signed DefWindowProcW(H w,U m,Word wp,Signed lp){return 0;}
Signed SendMessageW(H w,U m,Word wp,Signed lp){assert(m==0xf5);return windowProc(WIN,0x111,(Word)w,(Signed)w);}
void PostQuitMessage(int c){quit++;}
Word SetTimer(H w,Word a,U t,void*f){assert(t<=33);return 1;}
int KillTimer(H w,Word a){return 1;}
int MessageBoxW(H w,Text a,Text b,U type){assert(a&&b);dialogs++;return 1;}
H BeginPaint(H w,Paint*p){p->rc=damage;return DC;}
H CreateCompatibleDC(H d){return DC;}
H CreateCompatibleBitmap(H d,int w,int h){return OBJ;}
int EndPaint(H w,const Paint*p){return 1;}
int InvalidateRect(H w,const Rect*r,int erase){if(w==WIN)damage=r?*r:box(0,0,720,506);return 1;}
int DeleteDC(H d){return 1;}
int BitBlt(H d,int x,int y,int w,int h,H src,int sx,int sy,U o){assert(w>0&&h>0&&sx==x&&sy==y);return 1;}
H CreateFontW(int a,int b,int c,int d,int e,U f,U g,U h,U i,U j,U k,U l,U m,Text n){return OBJ;}
H CreateSolidBrush(U c){return OBJ;}
H SelectObject(H d,H o){assert(o);return OBJ;}
H CreatePen(int a,int b,U c){return OBJ;}
int DeleteObject(H o){return 1;}
int SetBkMode(H d,int a){return 1;}
int FillRect(H d,const Rect*r,H b){assert(r->b>=r->t&&r->r>=r->l);return 1;}
int DrawTextW(H d,Text t,int len,Rect*r,U flags){assert(t&&*t&&len==-1&&r->b>r->t&&r->r>r->l);nlabels++;return 1;}
int RoundRect(H d,int a,int b,int c,int e,int f,int g){buttons++;return 1;}
int DrawFocusRect(H d,const Rect*r){return 1;}
U SetTextColor(H d,U c){return 0;}
int instNeedsRefresh;
int currentTheme(void){return currentChoice;}
Text applyScheme(int t){
    assert(t==theme && t>=0 && t<2);
    applied++;
    lastApplied=t;
    if(needErr)return L"模拟应用失败";
    currentChoice=t;backup=1;return 0;
}
Text restoreScheme(void){
    restored++;
    if(needErr)return L"模拟恢复失败";
    currentChoice=-1;return 0;
}
static void click(H control){
    assert(control);
    windowProc(WIN,0x111,(Word)control,(Signed)control);
}
static void mockChoose(int t){
    int prevApps=applied,prevRestores=restored,prevActive=currentChoice,prevBackup=backup;
    click(t?lightBtn:darkBtn);
    assert(appliedTheme==prevActive && theme==t && applied==prevApps && restored==prevRestores && currentChoice==prevActive && backup==prevBackup);
}
static void checkGallery(int t){
    assert(theme==t);
    int previousDraws=draws;
    InvalidateRect(WIN,0,0);UpdateWindow(WIN);
    assert(draws>=previousDraws+17);
    for(int i=0;i<17;i++){
        int role=order[i];
        pt=(Point){px(cx(i)),px(cy(i))};
        windowProc(WIN,0x20,(Word)WIN,1);
        assert(current==expectedImages[t][role][animated(role)?frame:0][1]);
        hoverCount++;
    }
    pt=(Point){0,0};windowProc(WIN,0x20,(Word)WIN,1);assert(current==DEFAULT);
    for(int i=3;i<5;i++){
        pt=(Point){px(cx(i)),px(cy(i))};
        for(int j=1;j<=30;j++){
            tick=(1000*j+29)/30;int before=draws;
            windowProc(WIN,0x113,1,0);
            assert(frame==j%30&&current==expectedImages[t][order[i]][frame][1]);
            windowProc(WIN,0xf,0,0);assert(draws>=before+2);
        }
    }
    for(int k=0;k<4;k++){
        Button b={0};b.dc=DC;b.id=101+k;b.control=(H)(Word)b.id;
        b.state=16;b.rc=box(0,0,k<2?126:80,k<2?42:32);
        windowProc(WIN,0x2b,0,(Signed)&b);
    }
}
static void simulatePreview(void){
    assert(ready && draws>=17 && nlabels>=17 && totalPics==300);
    assert(primary==(H)101&&secondary==(H)102&&darkBtn==(H)103&&lightBtn==(H)104);
    assert(!applied&&!restored&&currentChoice==initialChoice&&backup==initialBackup);
    assert(appliedTheme==initialChoice);
    if(initialChoice>=0)assert(theme==initialChoice);
    else assert(theme==0 || theme==1);
    for(int i=0;i<34;i++){
        U n=0;assert(seenID[i]==1);
        assert(getAsset(i,&n)==data[i]&&n==sizes[i]);assert(!getAsset(i,0));
        int t=i/17,r=i%17;
        for(int f=0;f<(animated(r)?30:1);f++){
            assert(preview[t][r][f] && preview[t][r][f]==expectedImages[t][r][f][0]);
            assert(sample[t][r][f] && sample[t][r][f]==expectedImages[t][r][f][1]);
        }
        if(i>=17)assert(memcmp(data[i],data[i-17],n)!=0);
    }
    mockChoose(0);checkGallery(0);
    mockChoose(1);checkGallery(1);
    assert(!applied&&!restored&&currentChoice==initialChoice);
    foc=primary; // Tab and Enter must restore even before the first application.
}
static void simulateActions(void){
    assert(restored==1 && currentChoice==-1 && appliedTheme==-1 && backup==initialBackup);
    mockChoose(initialChoice==1?0:1);
    int t=theme;
    needErr=1;click(primary);
    assert(currentChoice==-1&&applied==1&&dialogs>=1&&backup==initialBackup&&!working&&lastApplied==t);
    needErr=0;mockChoose(t);click(primary);
    assert(applied==2&&lastApplied==t&&backup&&!working&&currentChoice==t);
    mockChoose(1-t);assert(currentChoice==t);
    click(primary);assert(applied==3&&lastApplied==1-t&&currentChoice==1-t&&backup);
    foc=secondary;needErr=1;click(secondary);
    assert(restored==2&&dialogs>=2&&backup&&currentChoice==1-t&&appliedTheme==1-t);
    needErr=0;instNeedsRefresh=1;click(secondary);
    assert(restored==3&&dialogs>=3&&backup&&currentChoice==-1&&appliedTheme==-1);
    instNeedsRefresh=0;
    windowProc(WIN,0x111,101|(1<<16),(Signed)primary);assert(applied==3);
    working=1;windowProc(WIN,0x10,0,0);assert(!closed);working=0;
}
int GetMessageW(Msg*m,H a,U b,U c){
    static const U keys[]={9,13,37,39,37,9,13,9,13,9,13,27};
    if(firstcall>=(int)(sizeof(keys)/sizeof(keys[0])))return 0;
    if(firstcall==0)simulatePreview();
    if(firstcall==1)assert(foc==secondary && !applied && !restored);
    if(firstcall==2)simulateActions();
    if(firstcall==3||firstcall==5)assert(theme==0&&foc==darkBtn);
    if(firstcall==4)assert(theme==1&&foc==lightBtn);
    if(firstcall==6)assert(theme==0&&foc==lightBtn);
    if(firstcall==7)assert(theme==1&&foc==lightBtn);
    if(firstcall==8)assert(theme==1&&foc==primary);
    if(firstcall>=2 && firstcall<=8)assert(backup && applied==3 && restored==3);
    if(firstcall==9)assert(backup && currentChoice==1 && applied==4);
    if(firstcall==10)assert(foc==secondary);
    if(firstcall==11)assert(backup && restored==4 && currentChoice==-1 && appliedTheme==-1);
    *m=(Msg){.message=0x100,.wp=keys[firstcall++]};return 1;
}
int main(int argc,char**argv){
    if(argc<3)return 2;
    dpispec=atoi(argv[1]);cursorSize=atoi(argv[2]);
    initialChoice=currentChoice=argc>3?atoi(argv[3]):-1;
    initialBackup=backup=argc>4?atoi(argv[4]):initialChoice>=0;
    assert(initialChoice>=-1 && initialChoice<=1);
    resources();
    if(!setjmp(stop))start();
    assert(destroyed==300&&quit==1&&closed==1&&applied==4&&restored==4&&backup&&dialogs>=3&&current==DEFAULT);
    assert(hoverCount==34);
    U sz=0;assert(!getAsset(-1,&sz)&&!getAsset(34,&sz));
    for(int i=0;i<34;i++)free(data[i]);
    printf("PASS: DPI %d, cursor %d, initial theme %d, backup %d, %d decodes, %d paints, %d hovers; both animations, switches, failures, keyboard, restore and cleanup.\n",dpi,cursorSize,initialChoice,initialBackup,totalPics,draws,hoverCount);
    return 0;
}
