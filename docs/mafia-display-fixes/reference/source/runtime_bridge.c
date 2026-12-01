/* Mafia display and loading-screen bridge, PE32, no CRT. Version-scoped experimental build. */
#include "loading_geometry.h"
typedef unsigned char u8;
typedef unsigned int u32;
typedef int BOOL;
typedef void *HANDLE;
typedef void *HMODULE;
#define WINAPI __stdcall
#define API __declspec(dllimport)
API HMODULE WINAPI GetModuleHandleA(const char*);
API u32 WINAPI GetModuleFileNameA(HMODULE,char*,u32);
API BOOL WINAPI VirtualProtect(void*,u32,u32,u32*);
API BOOL WINAPI FlushInstructionCache(HANDLE,const void*,u32);
API HANDLE WINAPI GetCurrentProcess(void);
API void WINAPI OutputDebugStringA(const char*);
API int WINAPI GetSystemMetrics(int);
API HANDLE WINAPI CreateWindowExA(u32,const char*,const char*,u32,int,int,int,int,HANDLE,HANDLE,HANDLE,void*);
API BOOL WINAPI SetWindowPos(HANDLE,HANDLE,int,int,int,int,u32);
API HANDLE WINAPI GetDesktopWindow(void);
API HANDLE WINAPI MonitorFromWindow(HANDLE,u32);
typedef struct {int left,top,right,bottom;} Rect;
typedef struct {u32 size;Rect monitor,work;u32 flags;} MonitorInfo;
API BOOL WINAPI GetMonitorInfoW(HANDLE,MonitorInfo*);
static u8 *gbase, *lsbase;
int _fltused = 0; /* MSVC ABI marker; freestanding build uses x87/SSE math. */
static u8 current_mode(void){return gbase[0x247ef9];}
// Mode 4 matches upstream zero-metric behavior; mode 2 remains unchanged.
static int WINAPI ModeMetrics(int index){
    if(current_mode()==4)return 0;
    if(current_mode()==2&&(index==4||index==7||index==8||index==15))return 0;
    if(current_mode()==1){typedef int (WINAPI *Fn)(int);Fn old=*(Fn*)(lsbase+0x9b1c8);return old(index);}
    return GetSystemMetrics(index);
}
static HANDLE WINAPI ModeCreateWindow(u32 ex,const char* cls,const char* title,u32 style,int x,int y,int w,int h,HANDLE parent,HANDLE menu,HANDLE instance,void* param){
    if(current_mode()==4){
        /* Match upstream frame removal and post-creation centering, preserving
         * the requested window size. Include the monitor origin for nonzero
         * desktop coordinates and fall back safely if the monitor query fails. */
        HANDLE window=CreateWindowExA(ex,cls,title,style&0xff30ffffu,x,y,w,h,parent,menu,instance,param);
        if(window && style!=0x50000000u && !parent && w>0 && h>0){
            MonitorInfo mi;mi.size=sizeof(mi);
            HANDLE mon=MonitorFromWindow(GetDesktopWindow(),2);
            if(mon && GetMonitorInfoW(mon,&mi)){
                int mw=mi.monitor.right-mi.monitor.left,mh=mi.monitor.bottom-mi.monitor.top;
                if(mw>0 && mh>0)SetWindowPos(window,0,mi.monitor.left+(mw-w)/2,mi.monitor.top+(mh-h)/2,w,h,0x14);
            }else{
                int sw=GetSystemMetrics(0),sh=GetSystemMetrics(1);
                if(sw>0 && sh>0)SetWindowPos(window,0,(sw-w)/2,(sh-h)/2,w,h,0x14);
            }
        }
        OutputDebugStringA("Mafia.SetupDisplay: borderless windowed requested\n");
        return window;
    }
    if(current_mode()==2 && !(style&0x40000000u)){
        style &= 0xff30ffffu; // remove native overlapped frame, as FusionFix does
        int sw=GetSystemMetrics(0),sh=GetSystemMetrics(1);
        if(w>0&&h>0&&sw>0&&sh>0){x=(sw-w)/2;y=(sh-h)/2;}
        OutputDebugStringA("Mafia.SetupDisplay: borderless window requested; desktop refresh rate applies\n");
    }
    return CreateWindowExA(ex,cls,title,style,x,y,w,h,parent,menu,instance,param);
}

static int same(const u8 *a,const u8 *b,u32 n) {for(u32 i=0;i<n;++i) if(a[i]!=b[i]) return 0;return 1;}
typedef struct { u8 *dst; const u8 *src; u32 n,old; } PatchOp;
// Validate every site first, then acquire every writable page before changing any code.
// Restore page protections in reverse order, including sites on shared pages.
static int apply_all(PatchOp *ops,int count){
 int i;u32 temp;for(i=0;i<count;i++)if(!VirtualProtect(ops[i].dst,ops[i].n,0x40,&ops[i].old))break;
 if(i!=count){while(i>0){--i;VirtualProtect(ops[i].dst,ops[i].n,ops[i].old,&temp);}return 0;}
 for(i=0;i<count;i++)for(u32 j=0;j<ops[i].n;j++)ops[i].dst[j]=ops[i].src[j];
 for(i=0;i<count;i++)FlushInstructionCache(GetCurrentProcess(),ops[i].dst,ops[i].n);
 for(i=count-1;i>=0;i--)if(!VirtualProtect(ops[i].dst,ops[i].n,ops[i].old,&temp))OutputDebugStringA("Mafia.SetupDisplay: page protection restore warning\n");
 return 1;
}
static void put32(u8 *p,u32 x){for(int i=0;i<4;i++)p[i]=(u8)(x>>(8*i));}
static int valid_image(u8 *p,u32 stamp,u32 size){if(!p||p[0]!='M'||p[1]!='Z')return 0;u32 h=*(u32*)(p+0x3c);if(h>0x1000||*(u32*)(p+h)!=0x4550||*(unsigned short*)(p+h+4)!=0x14c)return 0;return *(u32*)(p+h+8)==stamp && *(u32*)(p+h+24+56)==size;}
static int game_name(u8 *base){char name[1024];u32 n=GetModuleFileNameA((HMODULE)base,name,sizeof(name));if(!n||n>=sizeof(name))return 0;char *s=name;for(u32 i=0;i<n;i++)if(name[i]=='\\'||name[i]=='/')s=name+i+1;const char *expect="game.exe";while(*s&&*expect){char ch=*s++;if(ch>='A'&&ch<='Z')ch+=32;if(ch!=*expect++)return 0;}return !*s&&!*expect;}
/* Original renderer dispatcher uses ECX=this, one callee-cleaned stack argument. */
typedef void (__thiscall *RenderFn)(u8*,u32);
typedef u32 (WINAPI *DimensionFn)(void*);
static RenderFn render_original;
static u32 loading_caller;
static int loading_first_logged;
void * _AddressOfReturnAddress(void);
#pragma intrinsic(_AddressOfReturnAddress)
static HorizontalGeometry snapshot(u8 *obj){
    HorizontalGeometry h={*(float*)(obj+0x14),*(float*)(obj+0x1c),*(float*)(obj+0x24)};return h;
}
static void write_geometry(u8 *obj,HorizontalGeometry h){
    *(float*)(obj+0x14)=h.x;*(float*)(obj+0x1c)=h.width;*(float*)(obj+0x24)=h.relative_x;
}
/* The observed loading root has direct leaf children. Unknown layouts fall through untouched.
 * No heap addresses, saved resolution or fixed aspect ratio are used. */
static void __fastcall RenderLoading(u8 *root,void *unused,u32 mask){
    (void)unused;
    /* At the hooked call: [return, mask, saved EDI, saved ESI, caller return]. */
    const u32 *frame=(const u32*)_AddressOfReturnAddress();
    if(frame[4]!=loading_caller || !root || *(u32*)root!=(u32)(gbase+0x226180) || *(u32*)(root+4)!=1 || *(u32*)(root+0x2c)){
        render_original(root,mask);return;
    }
    void *renderer=*(void**)(gbase+0x247ee0);
    if(!renderer){render_original(root,mask);return;}
    void **vt=*(void***)renderer;
    u32 width=((DimensionFn)vt[0x70/4])(renderer);
    u32 height=((DimensionFn)vt[0x74/4])(renderer);
    HorizontalGeometry original=snapshot(root);float scale;
    if(!height || height>65536 || !loading_scale((float)width,original.x,original.width,&scale)){
        render_original(root,mask);return;
    }
    u32 begin=*(u32*)(root+0x34),end=*(u32*)(root+0x38),capacity=*(u32*)(root+0x3c);
    if(!begin || end<begin || capacity<end || (end-begin)%4 || end-begin>64*4 || end==begin){render_original(root,mask);return;}
    u32 count=(end-begin)/4;u8 **children=(u8**)begin;
    struct {u8 *obj;HorizontalGeometry h;} saved[64];
    int canvas=0;
    for(u32 i=0;i<count;i++){
        u8 *c=children[i];if(!c || *(u32*)(c+0x2c)!=(u32)root || *(u32*)(c+0x34)!=*(u32*)(c+0x38)) {render_original(root,mask);return;}
        u32 vtable=*(u32*)c;
        if(vtable!=(u32)(gbase+0x226280)&&vtable!=(u32)(gbase+0x226500)&&vtable!=(u32)(gbase+0x226600)&&vtable!=(u32)(gbase+0x226680)){render_original(root,mask);return;}
        saved[i].obj=c;saved[i].h=snapshot(c);
        HorizontalGeometry h=saved[i].h;
        if(!(h.x>=-65536.0f && h.x<=65536.0f && h.width>=0.0f && h.width<=65536.0f && h.relative_x>=-65536.0f && h.relative_x<=65536.0f)){render_original(root,mask);return;}
        for(u32 j=0;j<i;j++)if(saved[j].obj==c){render_original(root,mask);return;}
        if(*(u32*)(c+4)==0x63 && vtable==(u32)(gbase+0x226500) && h.width-original.width>=-2.0f && h.width-original.width<=2.0f)canvas=1;
    }
    if(!canvas){render_original(root,mask);return;}
    HorizontalGeometry full={0.0f,(float)width,0.0f};write_geometry(root,full);
    for(u32 i=0;i<count;i++)write_geometry(saved[i].obj,loading_transform(saved[i].h,original.x,scale));
    if(!loading_first_logged){loading_first_logged=1;OutputDebugStringA("Mafia.SetupDisplay: loading layout expanded using live renderer width\n");}
    render_original(root,mask);
    /* Restore exact originals after normal rendering, preventing repeated scaling. */
    for(u32 i=0;i<count;i++)write_geometry(saved[i].obj,saved[i].h);
    write_geometry(root,original);
}
static void install_loading(u8 *g){
    const u8 caller[]={0xe8,0x5b,0x6a,0,0};
    const u8 site[]={0x8b,0x4e,0x08,0x57,0xe8,0xff,0xf4,0xff,0xff};
    const u8 render[]={0x53,0x56,0x57,0x8b,0xf9,0x8b,0x47,0x08};
    if(!same(g+0x1e3d80,caller,5)||!same(g+0x1ea858,site,9)||!same(g+0x1e9d60,render,8)){
        OutputDebugStringA("Mafia.SetupDisplay: loading hook signature mismatch; skipped\n");return;
    }
    render_original=(RenderFn)(g+0x1e9d60);loading_caller=(u32)(g+0x1e3d85);
    u8 call[]={0xe8,0,0,0,0};u8 *at=g+0x1ea85c;put32(call+1,(u32)RenderLoading-((u32)at+5));
    PatchOp op={at,call,5,0};
    OutputDebugStringA(apply_all(&op,1)?"Mafia.SetupDisplay: loading hook installed\n":"Mafia.SetupDisplay: loading hook failed\n");
}
static void install_refresh(u8 *g,u8 *l){
    u8 source[]={0x8a,0x0d,0,0,0,0,0x88,0x4c,0x24,0x45};put32(source+2,(u32)(g+0x247ef2));
    u8 original[]={0x0f,0xb6,0x0d,0,0,0,0};put32(original+3,(u32)(l+0x1c55e5));
    u8 patch[]={0x8b,0x0d,0,0,0,0,0x90};put32(patch+2,(u32)(g+0x247ef2));
    u8 *at=l+0x6f2f6;
    if(!same(g+0x1bf8f6,source,10)){OutputDebugStringA("Mafia.SetupDisplay: HRR source mismatch; skipped\n");return;}
    if(same(at,patch,7))return;
    if(!same(at,original,7)){OutputDebugStringA("Mafia.SetupDisplay: HRR signature mismatch; skipped\n");return;}
    PatchOp op={at,patch,7,0};OutputDebugStringA(apply_all(&op,1)?"Mafia.SetupDisplay: HRR installed\n":"Mafia.SetupDisplay: HRR patch failed\n");
}
static void install_modes(u8 *g,u8 *l){
    const u8 sig[]={0xf6,0xda,0x1b,0xd2,0x83,0xe2,0x02};
    u8 *site=g+0x1bf8c2;
    u8 readMode[]={0x8a,0x15,0,0,0,0};put32(readMode+2,(u32)(g+0x247ef9));
    if(!same(g+0x1bf8ae,readMode,6)||!same(site,sig,sizeof(sig))){OutputDebugStringA("Mafia.SetupDisplay: Game mode signature mismatch; skipped\n");return;}
    u8 metricSig[]={0x8b,0x35,0,0,0,0},createSig[]={0x8b,0x35,0,0,0,0};
    put32(metricSig+2,(u32)(l+0x9b1c8));put32(createSig+2,(u32)(l+0x9b1d0));
    const u32 metricSites[]={0x6e8a5,0x71f13,0x72010};
    for(int i=0;i<3;i++)if(!same(l+metricSites[i],metricSig,6)){OutputDebugStringA("Mafia.SetupDisplay: metric signature mismatch; skipped\n");return;}
    if(!same(l+0x6e9e0,createSig,6)){OutputDebugStringA("Mafia.SetupDisplay: window signature mismatch; skipped\n");return;}
    u8 metricPatch[]={0xbe,0,0,0,0,0x90},createPatch[]={0xbe,0,0,0,0,0x90};
    put32(metricPatch+1,(u32)ModeMetrics);put32(createPatch+1,(u32)ModeCreateWindow);
    // SHR DL,1: carry is bit 0, so modes 0,2,4 are windowed; 1 is exclusive.
    const u8 modePatch[]={0xd0,0xea};
    PatchOp ops[5];int n=0;
    for(int i=0;i<3;i++)ops[n++]=(PatchOp){l+metricSites[i],metricPatch,6,0};
    ops[n++]=(PatchOp){l+0x6e9e0,createPatch,6,0};ops[n++]=(PatchOp){site,modePatch,2,0};
    OutputDebugStringA(apply_all(ops,n)?"Mafia.SetupDisplay: modes installed\n":"Mafia.SetupDisplay: mode patch failed\n");
}
BOOL WINAPI DllMain(HMODULE self,u32 reason,void *reserved){
    (void)self;(void)reserved;if(reason!=1)return 1;
    u8 *g=(u8*)GetModuleHandleA((const char*)0);if(!game_name(g))return 1;
    u8 *l=(u8*)GetModuleHandleA("LS3DF.dll");
    if(!valid_image(g,0x72454562,0x2dad76)){OutputDebugStringA("Mafia.SetupDisplay: unsupported Game.exe; skipped\n");return 1;}
    gbase=g;lsbase=l;
    if(valid_image(l,0x3ef851b2,0x1f3000)){install_refresh(g,l);install_modes(g,l);}
    else OutputDebugStringA("Mafia.SetupDisplay: unsupported LS3DF; display patches skipped\n");
    install_loading(g);return 1;
}
