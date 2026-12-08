// ============================================================
//  NaMosca v1.0 - Mira externa leve para Windows
//  C++ puro + Win32 + GDI+  (sem frameworks, exe pequeno ~200KB)
//  Nao injeta nada no jogo: e so uma janela transparente
//  e "clicavel por baixo" desenhada por cima da tela.
// ============================================================
#define UNICODE
#define _UNICODE
#include <algorithm>
#include <vector>
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <psapi.h>
using std::min;   // gdiplus precisa disso
using std::max;
#include <gdiplus.h>
using namespace Gdiplus;

#ifdef _MSC_VER
#pragma comment(lib,"gdiplus.lib")
#pragma comment(lib,"comdlg32.lib")
#pragma comment(lib,"psapi.lib")
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"gdi32.lib")
#endif

static int imin(int a,int b){return a<b?a:b;}
static int imax(int a,int b){return a>b?a:b;}
static int iclamp(int v,int a,int b){return v<a?a:(v>b?b:v);}

// ---------------- configuracao ----------------
enum { P_HOME, P_AIM, P_SET, P_THEME, P_ABOUT };
struct Cfg { int style,color,size,thick,outline,offx,offy,opacity,theme,startOn,topmost; };
static Cfg cfg;
static wchar_t ini[MAX_PATH];
static const int THEMES[6]={0xFF0080,0x00E5FF,0x39FF14,0xFF3030,0xB15CFF,0xFFB000};
static const wchar_t* STY[7]={L"Cruz Simples",L"Cruz com Ponto",L"Cruz Completa",L"Ponto",
                              L"C\u00EDrculo",L"C\u00EDrculo com Ponto",L"Formato T"};

static void Defaults(){ Cfg d={0,0xFF0080,6,2,1,0,0,100,0,1,1}; cfg=d; }
static int  GI(const wchar_t*k,int d){return (int)GetPrivateProfileIntW(L"NaMosca",k,d,ini);}
static void SI(const wchar_t*k,int v){wchar_t b[32];_snwprintf(b,32,L"%d",v);WritePrivateProfileStringW(L"NaMosca",k,b,ini);}
static void LoadCfg(){
    GetModuleFileNameW(NULL,ini,MAX_PATH);
    wchar_t*p=wcsrchr(ini,L'\\'); if(p) wcscpy(p+1,L"NaMosca.ini");
    Defaults();
    cfg.style=iclamp(GI(L"style",cfg.style),0,6);
    cfg.color=iclamp(GI(L"color",cfg.color),0,0xFFFFFF);
    cfg.size=iclamp(GI(L"size",cfg.size),2,40);
    cfg.thick=iclamp(GI(L"thick",cfg.thick),1,8);
    cfg.outline=GI(L"outline",cfg.outline)?1:0;
    cfg.offx=iclamp(GI(L"offx",cfg.offx),-200,200);
    cfg.offy=iclamp(GI(L"offy",cfg.offy),-200,200);
    cfg.opacity=iclamp(GI(L"opacity",cfg.opacity),20,100);
    cfg.theme=iclamp(GI(L"theme",cfg.theme),0,5);
    cfg.startOn=GI(L"startOn",cfg.startOn)?1:0;
    cfg.topmost=GI(L"topmost",cfg.topmost)?1:0;
}
static void SaveCfg(){
    SI(L"style",cfg.style);SI(L"color",cfg.color);SI(L"size",cfg.size);SI(L"thick",cfg.thick);
    SI(L"outline",cfg.outline);SI(L"offx",cfg.offx);SI(L"offy",cfg.offy);SI(L"opacity",cfg.opacity);
    SI(L"theme",cfg.theme);SI(L"startOn",cfg.startOn);SI(L"topmost",cfg.topmost);
}

// ---------------- globais ----------------
static const int W=826,H=465;
static HWND hMain=NULL,hOv=NULL;
static float S=1.0f;
static int  page=P_HOME;
static bool crossOn=true, comboOpen=false;
static const int OV=200;
static HDC ovDC=NULL; static HBITMAP ovBmp=NULL; static void* ovBits=NULL;

static Color C(int rgb,int a=255){return Color((BYTE)a,(BYTE)((rgb>>16)&255),(BYTE)((rgb>>8)&255),(BYTE)(rgb&255));}
static Color Acc(int a=255){return C(THEMES[cfg.theme],a);}
static Color TXT(){return Color(255,238,232,238);}
static Color DIM(){return Color(255,175,165,175);}

// ---------------- desenho da mira ----------------
static void DrawCross(Graphics&g,int cx,int cy,int sc,int alpha){
    int size=cfg.size*sc, t=cfg.thick*sc, gp=imax(2*sc,size/2), h=t/2, st=cfg.style;
    std::vector<Rect> r; bool ring=false; int rad=0;
    if(st==0||st==1||st==6){
        r.push_back(Rect(cx+gp,cy-h,size,t));
        r.push_back(Rect(cx-gp-size,cy-h,size,t));
        r.push_back(Rect(cx-h,cy+gp,t,size));
        if(st!=6) r.push_back(Rect(cx-h,cy-gp-size,t,size));
    }
    if(st==2){ int L=gp+size; r.push_back(Rect(cx-L,cy-h,2*L,t)); r.push_back(Rect(cx-h,cy-L,t,2*L)); }
    if(st==1||st==3||st==5){ int d=imax(t,2*sc); r.push_back(Rect(cx-d/2,cy-d/2,d,d)); }
    if(st==4||st==5){ ring=true; rad=size+2*sc; }
    int o=imax(1,sc);
    if(cfg.outline){
        SolidBrush ob(Color((BYTE)alpha,0,0,0));
        for(size_t i=0;i<r.size();i++) g.FillRectangle(&ob,Rect(r[i].X-o,r[i].Y-o,r[i].Width+2*o,r[i].Height+2*o));
        if(ring){ g.SetSmoothingMode(SmoothingModeAntiAlias); Pen op(Color((BYTE)alpha,0,0,0),(REAL)(t+2*o)); g.DrawEllipse(&op,cx-rad,cy-rad,2*rad,2*rad); }
    }
    SolidBrush cb(C(cfg.color,alpha));
    if(ring){ g.SetSmoothingMode(SmoothingModeAntiAlias); Pen p(C(cfg.color,alpha),(REAL)t); g.DrawEllipse(&p,cx-rad,cy-rad,2*rad,2*rad); }
    for(size_t i=0;i<r.size();i++) g.FillRectangle(&cb,r[i]);
}

// ---------------- overlay (a mira na tela) ----------------
static void InitOverlay(HINSTANCE hi){
    WNDCLASSW wc; ZeroMemory(&wc,sizeof(wc));
    wc.lpfnWndProc=DefWindowProcW; wc.hInstance=hi; wc.lpszClassName=L"NaMoscaOverlay";
    RegisterClassW(&wc);
    hOv=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,
        L"NaMoscaOverlay",L"NaMoscaOverlay",WS_POPUP,0,0,OV,OV,NULL,NULL,hi,NULL);
    BITMAPINFO bi; ZeroMemory(&bi,sizeof(bi));
    bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth=OV; bi.bmiHeader.biHeight=-OV;
    bi.bmiHeader.biPlanes=1; bi.bmiHeader.biBitCount=32; bi.bmiHeader.biCompression=BI_RGB;
    HDC sdc=GetDC(NULL);
    ovDC=CreateCompatibleDC(sdc);
    ovBmp=CreateDIBSection(sdc,&bi,DIB_RGB_COLORS,&ovBits,NULL,0);
    SelectObject(ovDC,ovBmp);
    ReleaseDC(NULL,sdc);
}
static void UpdateOverlay(){
    if(!hOv||!ovBits) return;
    ZeroMemory(ovBits,OV*OV*4);
    {
        Bitmap bmp(OV,OV,OV*4,PixelFormat32bppPARGB,(BYTE*)ovBits);
        Graphics g(&bmp);
        DrawCross(g,OV/2,OV/2,1,255*cfg.opacity/100);
    }
    int sx=GetSystemMetrics(SM_CXSCREEN), sy=GetSystemMetrics(SM_CYSCREEN);
    POINT pos={sx/2+cfg.offx-OV/2, sy/2+cfg.offy-OV/2};
    SIZE sz={OV,OV}; POINT src={0,0};
    BLENDFUNCTION bf; bf.BlendOp=AC_SRC_OVER; bf.BlendFlags=0; bf.SourceConstantAlpha=255; bf.AlphaFormat=AC_SRC_ALPHA;
    UpdateLayeredWindow(hOv,NULL,&pos,&sz,ovDC,&src,0,&bf,ULW_ALPHA);
    if(crossOn){
        ShowWindow(hOv,SW_SHOWNOACTIVATE);
        if(cfg.topmost) SetWindowPos(hOv,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    } else ShowWindow(hOv,SW_HIDE);
}
static void Apply(bool save=true){
    UpdateOverlay(); if(save) SaveCfg();
    if(hMain) InvalidateRect(hMain,NULL,FALSE);
}

// ---------------- controles (sliders e toggles) ----------------
struct Sl{Rect hit;int tx,tw,mn,mx;int*v;};
struct Tg{Rect r;int*v;};
static std::vector<Sl> sls; static std::vector<Tg> tgs;
static int dragIdx=-1;
static void Build(){
    sls.clear(); tgs.clear();
    if(page==P_HOME){
        Sl a={Rect(578,238,112,20),584,100,2,40,&cfg.size};  sls.push_back(a);
        Sl b={Rect(578,262,112,20),584,100,1,8,&cfg.thick};  sls.push_back(b);
        Tg t={Rect(546,287,32,16),&cfg.outline};             tgs.push_back(t);
    } else if(page==P_AIM){
        Sl a={Rect(588,176,100,20),592,92,-200,200,&cfg.offx};  sls.push_back(a);
        Sl b={Rect(588,208,100,20),592,92,-200,200,&cfg.offy};  sls.push_back(b);
        Sl c={Rect(588,240,100,20),592,92,20,100,&cfg.opacity}; sls.push_back(c);
    } else if(page==P_SET){
        Tg a={Rect(640,176,32,16),&cfg.startOn}; tgs.push_back(a);
        Tg b={Rect(640,220,32,16),&cfg.topmost}; tgs.push_back(b);
    }
}
static void SlSet(const Sl&s,int mx_){
    float t=(float)(mx_-s.tx)/(float)s.tw; if(t<0)t=0; if(t>1)t=1;
    *s.v=s.mn+(int)(t*(s.mx-s.mn)+0.5f);
}

// ---------------- helpers de desenho ----------------
static void RRPath(GraphicsPath&p,float x,float y,float w,float h,float r){
    p.AddArc(x,y,r*2,r*2,180.f,90.f);
    p.AddArc(x+w-2*r,y,r*2,r*2,270.f,90.f);
    p.AddArc(x+w-2*r,y+h-2*r,r*2,r*2,0.f,90.f);
    p.AddArc(x,y+h-2*r,r*2,r*2,90.f,90.f);
    p.CloseFigure();
}
static void Txt(Graphics&g,const wchar_t*s,float x,float y,float w,float h,float px,Color c,int st=0,int al=0){
    FontFamily ff(L"Segoe UI"); Font f(&ff,px,st,UnitPixel);
    StringFormat sf; sf.SetAlignment((StringAlignment)al); sf.SetLineAlignment(StringAlignmentCenter);
    sf.SetFormatFlags(StringFormatFlagsNoWrap);
    SolidBrush b(c); g.DrawString(s,-1,&f,RectF(x,y,w,h),&sf,&b);
}
static void Glow(Graphics&g,float cx,float cy,float r,int a){
    GraphicsPath p; p.AddEllipse(cx-r,cy-r,2*r,2*r);
    PathGradientBrush pb(&p); pb.SetCenterColor(Acc(a));
    Color sur=Acc(0); INT n=1; pb.SetSurroundColors(&sur,&n);
    g.FillPath(&pb,&p);
}
static void Icon(Graphics&g,int k,float x,float y,float s,Color c){
    Pen p(c,1.8f);
    switch(k){
    case 0:{ PointF pt[7]={PointF(x+s*.5f,y+s*.05f),PointF(x+s*.05f,y+s*.5f),PointF(x+s*.2f,y+s*.5f),PointF(x+s*.2f,y+s*.95f),
                           PointF(x+s*.8f,y+s*.95f),PointF(x+s*.8f,y+s*.5f),PointF(x+s*.95f,y+s*.5f)}; g.DrawPolygon(&p,pt,7); break; }
    case 1:{ g.DrawEllipse(&p,x+s*.2f,y+s*.2f,s*.6f,s*.6f);
             g.DrawLine(&p,x+s*.5f,y,x+s*.5f,y+s*.3f); g.DrawLine(&p,x+s*.5f,y+s*.7f,x+s*.5f,y+s);
             g.DrawLine(&p,x,y+s*.5f,x+s*.3f,y+s*.5f); g.DrawLine(&p,x+s*.7f,y+s*.5f,x+s,y+s*.5f); break; }
    case 2:{ Pen dp(c,3.5f); dp.SetDashStyle(DashStyleDot); g.DrawEllipse(&dp,x+s*.12f,y+s*.12f,s*.76f,s*.76f);
             g.DrawEllipse(&p,x+s*.3f,y+s*.3f,s*.4f,s*.4f); break; }
    case 3:{ g.DrawEllipse(&p,x+s*.05f,y+s*.1f,s*.9f,s*.8f); SolidBrush b(c);
             g.FillEllipse(&b,x+s*.25f,y+s*.35f,s*.14f,s*.14f); g.FillEllipse(&b,x+s*.5f,y+s*.25f,s*.14f,s*.14f);
             g.FillEllipse(&b,x+s*.65f,y+s*.5f,s*.14f,s*.14f); break; }
    case 4:{ g.DrawEllipse(&p,x+s*.05f,y+s*.05f,s*.9f,s*.9f); g.DrawLine(&p,x+s*.5f,y+s*.45f,x+s*.5f,y+s*.75f);
             SolidBrush b(c); g.FillEllipse(&b,x+s*.44f,y+s*.25f,s*.12f,s*.12f); break; }
    case 5:{ PointF pt[6]={PointF(x+s*.6f,y),PointF(x+s*.2f,y+s*.55f),PointF(x+s*.48f,y+s*.55f),PointF(x+s*.38f,y+s),
                           PointF(x+s*.8f,y+s*.4f),PointF(x+s*.52f,y+s*.4f)}; SolidBrush b(c); g.FillPolygon(&b,pt,6); break; }
    }
}
static void Panel(Graphics&g,float x,float y,float w,float h){
    GraphicsPath p; RRPath(p,x,y,w,h,12);
    SolidBrush f(Color(175,8,2,6)); g.FillPath(&f,&p);
    Pen g1(Acc(25),7); g.DrawPath(&g1,&p);
    Pen g2(Acc(60),3.5f); g.DrawPath(&g2,&p);
    Pen bp(Acc(235),1.4f); g.DrawPath(&bp,&p);
}
static void PanelT(Graphics&g,float x,float y,float w,float h,const wchar_t*title,int icon){
    Panel(g,x,y,w,h); Icon(g,icon,x+14,y+11,17,Acc(255));
    Txt(g,title,x+40,y+8,w-60,24,14,TXT,FontStyleBold);
}
static void Box(Graphics&g,float x,float y,float w,float h,const wchar_t*s,float px=13){
    GraphicsPath p; RRPath(p,x,y,w,h,6);
    SolidBrush f(Color(255,18,8,14)); g.FillPath(&f,&p);
    Pen bp(Acc(160),1.1f); g.DrawPath(&bp,&p);
    Txt(g,s,x,y,w,h,px,TXT,0,1);
}
static void Btn(Graphics&g,Rect r,const wchar_t*s){
    GraphicsPath p; RRPath(p,(float)r.X,(float)r.Y,(float)r.Width,(float)r.Height,8);
    SolidBrush f(Acc(45)); g.FillPath(&f,&p);
    Pen bp(Acc(255),1.4f); g.DrawPath(&bp,&p);
    Txt(g,s,(float)r.X,(float)r.Y,(float)r.Width,(float)r.Height,13,TXT,FontStyleBold,1);
}
static void Toggle(Graphics&g,Rect r,bool on){
    GraphicsPath p; RRPath(p,(float)r.X,(float)r.Y,(float)r.Width,(float)r.Height,r.Height/2.f);
    SolidBrush f(on?Acc(255):Color(255,60,50,58)); g.FillPath(&f,&p);
    SolidBrush k(Color(255,255,255,255));
    float kx=on?(float)(r.X+r.Width-r.Height+2):(float)(r.X+2);
    g.FillEllipse(&k,kx,(float)(r.Y+2),(float)(r.Height-4),(float)(r.Height-4));
}
static void Preview(Graphics&g,int cx,int cy){
    int sz=cfg.size, ext=sz+imax(2,sz/2)+2;
    int s=iclamp(60/ext,1,4);
    DrawCross(g,cx,cy,s,255);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
}
static void Crown(Graphics&g,float x,float y,float s,Color c){
    PointF pt[7]={PointF(x,y+s*.75f),PointF(x,y+s*.2f),PointF(x+s*.28f,y+s*.45f),PointF(x+s*.5f,y),
                  PointF(x+s*.72f,y+s*.45f),PointF(x+s,y+s*.2f),PointF(x+s,y+s*.75f)};
    SolidBrush b(c); g.FillPolygon(&b,pt,7);
}

static int GetHz(){ DEVMODEW dm; ZeroMemory(&dm,sizeof(dm)); dm.dmSize=sizeof(dm);
    EnumDisplaySettingsW(NULL,ENUM_CURRENT_SETTINGS,&dm); return (int)dm.dmDisplayFrequency; }
static int GetRamMB(){ PROCESS_MEMORY_COUNTERS m; ZeroMemory(&m,sizeof(m)); m.cb=sizeof(m);
    GetProcessMemoryInfo(GetCurrentProcess(),&m,sizeof(m)); return (int)(m.WorkingSetSize/(1024*1024)); }

// ---------------- pintura da interface ----------------
static void PaintUI(Graphics&g){
    Build();
    // fundo
    LinearGradientBrush bg(Rect(0,0,W,H),Color(255,6,2,5),Color(255,26,4,16),LinearGradientModeForwardDiagonal);
    g.FillRectangle(&bg,0,0,W,H);
    Glow(g,740,330,300,80); Glow(g,40,40,220,45); Glow(g,780,60,160,50);

    // barra de titulo
    Pen wp(Acc(255),2.f);
    g.DrawLine(&wp,722.f,18.f,736.f,18.f);
    g.DrawLine(&wp,792.f,12.f,806.f,26.f); g.DrawLine(&wp,806.f,12.f,792.f,26.f);

    // logo
    Pen lp(Acc(255),3.5f);
    g.DrawEllipse(&lp,38.f,44.f,44.f,44.f);
    g.DrawLine(&lp,60.f,36.f,60.f,52.f); g.DrawLine(&lp,60.f,80.f,60.f,96.f);
    g.DrawLine(&lp,30.f,66.f,46.f,66.f); g.DrawLine(&lp,74.f,66.f,90.f,66.f);
    { SolidBrush d(Acc(255)); g.FillEllipse(&d,56.f,62.f,8.f,8.f); }
    Txt(g,L"NaMosca",103,36,260,64,54,Acc(255),FontStyleBold|FontStyleItalic);
    Txt(g,L"NaMosca",100,33,260,64,54,Color(255,250,245,250),FontStyleBold|FontStyleItalic);
    Txt(g,L"MIRA PRECISA, JOGO MAIS F\u00C1CIL!",104,92,270,16,11,Acc(255),FontStyleBold|FontStyleItalic);
    Crown(g,352,24,30,Acc(255));

    // sidebar
    const wchar_t* NAV[5]={L"In\u00EDcio",L"Mira",L"Configura\u00E7\u00F5es",L"Tema",L"Sobre"};
    for(int i=0;i<5;i++){
        float y=(float)(132+i*36);
        if(i==page){
            GraphicsPath p; RRPath(p,12,y,126,32,8);
            SolidBrush f(Acc(40)); g.FillPath(&f,&p);
            Pen g1(Acc(50),5); g.DrawPath(&g1,&p);
            Pen bp(Acc(255),1.5f); g.DrawPath(&bp,&p);
        }
        Icon(g,i,24,y+7,18,i==page?Acc(255):TXT());
        Txt(g,NAV[i],52,y,84,32,13,TXT,i==page?FontStyleBold:0);
    }
    Txt(g,L"NaMosca",20,326,118,34,28,Color(255,250,245,250),FontStyleBold|FontStyleItalic);
    Txt(g,L"SEMPRE",22,362,116,20,16,Acc(255),FontStyleBold|FontStyleItalic);
    Txt(g,L"NA FRENTE!",22,380,116,24,19,Color(255,250,245,250),FontStyleBold|FontStyleItalic);

    // ===== paginas =====
    wchar_t buf[64];
    if(page==P_HOME){
        PanelT(g,157,135,288,177,L"Pr\u00E9via da Mira",1);
        Preview(g,301,233);
        PanelT(g,460,138,236,174,L"Estilo da Mira",2);
        { GraphicsPath p; RRPath(p,472,172,210,26,8);
          SolidBrush f(Color(255,18,8,14)); g.FillPath(&f,&p);
          Pen bp(Acc(200),1.2f); g.DrawPath(&bp,&p);
          Txt(g,STY[cfg.style],484,172,170,26,13,TXT);
          Pen cp(Acc(255),2.f); g.DrawLine(&cp,662.f,183.f,668.f,189.f); g.DrawLine(&cp,668.f,189.f,674.f,183.f); }
        Txt(g,L"Cor da Mira",472,210,100,26,13,TXT);
        { GraphicsPath p; RRPath(p,585,211,22,22,6); SolidBrush sb(C(cfg.color)); g.FillPath(&sb,&p);
          Pen bp(Acc(255),1.2f); g.DrawPath(&bp,&p);
          _snwprintf(buf,64,L"#%06X",cfg.color); Box(g,614,210,70,24,buf); }
        Txt(g,L"Tamanho",472,236,70,22,13,TXT);
        _snwprintf(buf,64,L"%d",cfg.size); Box(g,546,236,28,22,buf);
        Txt(g,L"Espessura",472,261,70,22,13,TXT);
        _snwprintf(buf,64,L"%d",cfg.thick); Box(g,546,261,28,22,buf);
        Txt(g,L"Contorno",472,285,70,22,13,TXT);

        PanelT(g,157,324,241,87,L"Atalhos",5);
        Txt(g,L"Alternar Mira:",172,353,120,24,13,TXT);   Box(g,302,354,80,22,L"F6");
        Txt(g,L"Mostrar/Esconder:",172,381,130,24,13,TXT); Box(g,302,382,80,22,L"F7");

        PanelT(g,408,324,288,87,L"Status",5);
        Color ok=crossOn?Color(255,0,255,70):Color(255,255,90,90);
        { SolidBrush b(ok); g.FillEllipse(&b,422.f,357.f,20.f,20.f);
          Pen cp(Color(255,10,10,10),2.2f);
          g.DrawLine(&cp,427.f,367.f,431.f,371.f); g.DrawLine(&cp,431.f,371.f,438.f,362.f); }
        Txt(g,crossOn?L"Mira Ativa":L"Mira Desativada",448,354,170,26,19,ok,FontStyleBold);
        Txt(g,crossOn?L"Tudo funcionando perfeitamente!":L"Aperte F6 (ou clique aqui) para ativar.",422,384,260,20,12,DIM());
        Crown(g,640,340,40,Acc(255));
    }
    else if(page==P_AIM){
        PanelT(g,157,135,288,276,L"Pr\u00E9via da Mira",1);
        Preview(g,301,273);
        PanelT(g,460,138,236,273,L"Posi\u00E7\u00E3o e Opacidade",2);
        Txt(g,L"Posi\u00E7\u00E3o X",472,176,66,22,13,TXT);
        Txt(g,L"Posi\u00E7\u00E3o Y",472,208,66,22,13,TXT);
        Txt(g,L"Opacidade",472,240,66,22,13,TXT);
        _snwprintf(buf,64,L"%d",cfg.offx); Box(g,540,176,44,22,buf);
        _snwprintf(buf,64,L"%d",cfg.offy); Box(g,540,208,44,22,buf);
        _snwprintf(buf,64,L"%d%%",cfg.opacity); Box(g,540,240,44,22,buf);
        Btn(g,Rect(472,284,210,30),L"Centralizar mira");
        Txt(g,L"Ajuste se o centro do jogo n\u00E3o for o centro da tela.",472,324,212,40,11,DIM());
    }
    else if(page==P_SET){
        PanelT(g,157,135,539,276,L"Configura\u00E7\u00F5es",2);
        Txt(g,L"Ligar a mira ao abrir o programa",176,172,440,24,13,TXT);
        Txt(g,L"Manter a mira sempre por cima da tela",176,216,440,24,13,TXT);
        Txt(g,L"Atalhos: F6 liga/desliga a mira  |  F7 mostra/esconde esta janela",176,254,500,24,12,DIM());
        Btn(g,Rect(176,300,170,30),L"Restaurar padr\u00F5es");
    }
    else if(page==P_THEME){
        PanelT(g,157,135,539,276,L"Tema",3);
        Txt(g,L"Cor de destaque da interface",176,172,400,24,13,TXT);
        for(int i=0;i<6;i++){
            float x=(float)(184+i*76);
            SolidBrush b(C(THEMES[i])); g.FillEllipse(&b,x,215.f,48.f,48.f);
            if(i==cfg.theme){ Pen rp(Color(255,255,255,255),2.5f); g.DrawEllipse(&rp,x-5,210.f,58.f,58.f); }
        }
        Txt(g,L"A cor da mira em si voc\u00EA escolhe na tela In\u00EDcio.",176,290,480,24,12,DIM());
    }
    else {
        PanelT(g,157,135,539,276,L"Sobre",4);
        Txt(g,L"NaMosca  v1.0",176,176,400,30,22,Acc(255),FontStyleBold);
        Txt(g,L"Mira externa leve para Windows (menos de 1 MB).",176,214,500,22,13,TXT);
        Txt(g,L"N\u00E3o injeta nada no jogo: \u00E9 s\u00F3 uma janela transparente por cima da tela.",176,238,510,22,13,TXT);
        Txt(g,L"Dica: jogue em modo Janela / Janela sem bordas para a mira aparecer.",176,270,510,22,13,DIM());
        Txt(g,L"Use por sua conta e risco em jogos/servidores que permitam mira externa.",176,294,510,22,13,DIM());
    }

    // sliders e toggles
    for(size_t i=0;i<sls.size();i++){
        const Sl&s=sls[i]; float cy=(float)(s.hit.Y+10);
        float t=(float)(*s.v-s.mn)/(float)(s.mx-s.mn);
        Pen tp(Color(255,70,55,65),4.f); tp.SetStartCap(LineCapRound); tp.SetEndCap(LineCapRound);
        g.DrawLine(&tp,(float)s.tx,cy,(float)(s.tx+s.tw),cy);
        Pen ap(Acc(255),4.f); ap.SetStartCap(LineCapRound); ap.SetEndCap(LineCapRound);
        g.DrawLine(&ap,(float)s.tx,cy,(float)s.tx+t*s.tw,cy);
        SolidBrush k(Acc(255)); g.FillEllipse(&k,(float)s.tx+t*s.tw-5.5f,cy-5.5f,11.f,11.f);
    }
    for(size_t i=0;i<tgs.size();i++) Toggle(g,tgs[i].r,*tgs[i].v!=0);

    // rodape
    Pen fl(Acc(120),1.f); g.DrawLine(&fl,0.f,430.f,(float)W,430.f);
    _snwprintf(buf,64,L"Tela: %d Hz",GetHz());   Icon(g,5,22,439,16,Acc(255)); Txt(g,buf,46,436,120,24,12,TXT);
    _snwprintf(buf,64,L"RAM: %d MB",GetRamMB()); Txt(g,buf,170,436,120,24,12,TXT);
    { SolidBrush b(crossOn?Color(255,0,255,70):Color(255,255,90,90)); g.FillEllipse(&b,272.f,442.f,12.f,12.f); }
    Txt(g,crossOn?L"Mira: Ligada":L"Mira: Desligada",292,436,150,24,12,crossOn?Color(255,0,255,70):Color(255,255,90,90));

    // lista do combo por cima de tudo
    if(comboOpen && page==P_HOME){
        GraphicsPath p; RRPath(p,472,198,210,7*24+4,8);
        SolidBrush f(Color(250,16,6,12)); g.FillPath(&f,&p);
        Pen bp(Acc(255),1.3f); g.DrawPath(&bp,&p);
        for(int i=0;i<7;i++){
            if(i==cfg.style){ SolidBrush hf(Acc(50)); g.FillRectangle(&hf,474,200+i*24,206,24); }
            Txt(g,STY[i],484,200+i*24.f,190,24,13,TXT);
        }
    }
}

// ---------------- janela principal ----------------
static void PickColor(){
    static COLORREF cust[16];
    CHOOSECOLORW cc; ZeroMemory(&cc,sizeof(cc));
    cc.lStructSize=sizeof(cc); cc.hwndOwner=hMain; cc.lpCustColors=cust;
    cc.rgbResult=RGB((cfg.color>>16)&255,(cfg.color>>8)&255,cfg.color&255);
    cc.Flags=CC_FULLOPEN|CC_RGBINIT;
    if(ChooseColorW(&cc)) cfg.color=(GetRValue(cc.rgbResult)<<16)|(GetGValue(cc.rgbResult)<<8)|GetBValue(cc.rgbResult);
}
static void ToggleWindow(){
    if(IsWindowVisible(hMain)&&!IsIconic(hMain)) ShowWindow(hMain,SW_HIDE);
    else { ShowWindow(hMain,SW_SHOW); ShowWindow(hMain,SW_RESTORE); SetForegroundWindow(hMain); }
}

static LRESULT CALLBACK WndProc(HWND h,UINT m,WPARAM wp,LPARAM lp){
    switch(m){
    case WM_ERASEBKGND: return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps);
        RECT rc; GetClientRect(h,&rc);
        HDC mdc=CreateCompatibleDC(dc); HBITMAP mb=CreateCompatibleBitmap(dc,rc.right,rc.bottom);
        HGDIOBJ old=SelectObject(mdc,mb);
        { Graphics g(mdc); g.SetSmoothingMode(SmoothingModeAntiAlias);
          g.SetTextRenderingHint(TextRenderingHintAntiAlias); g.ScaleTransform(S,S); PaintUI(g); }
        BitBlt(dc,0,0,rc.right,rc.bottom,mdc,0,0,SRCCOPY);
        SelectObject(mdc,old); DeleteObject(mb); DeleteDC(mdc);
        EndPaint(h,&ps); return 0; }
    case WM_NCHITTEST:{
        POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}; ScreenToClient(h,&p);
        if(p.y/S<40 && p.x/S<706) return HTCAPTION;
        return HTCLIENT; }
    case WM_TIMER:
        if(crossOn && cfg.topmost && hOv) SetWindowPos(hOv,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
        if(IsWindowVisible(h)&&!IsIconic(h)) InvalidateRect(h,NULL,FALSE);
        return 0;
    case WM_HOTKEY:
        if(wp==1){ crossOn=!crossOn; Apply(false); }
        else if(wp==2) ToggleWindow();
        return 0;
    case WM_LBUTTONDOWN:{
        int x=(int)(GET_X_LPARAM(lp)/S), y=(int)(GET_Y_LPARAM(lp)/S);
        Build();
        if(x>=780&&y<40){ DestroyWindow(h); return 0; }
        if(x>=712&&y<40){ ShowWindow(h,SW_MINIMIZE); return 0; }
        if(comboOpen && page==P_HOME){
            for(int i=0;i<7;i++) if(Rect(472,198+i*24,210,24).Contains(x,y)){ cfg.style=i; break; }
            comboOpen=false; Apply(); return 0;
        }
        for(int i=0;i<5;i++) if(Rect(12,132+i*36,126,32).Contains(x,y)){ page=i; comboOpen=false; InvalidateRect(h,NULL,FALSE); return 0; }
        for(size_t i=0;i<sls.size();i++) if(sls[i].hit.Contains(x,y)){
            dragIdx=(int)i; SetCapture(h); SlSet(sls[i],x); Apply(false); return 0; }
        for(size_t i=0;i<tgs.size();i++) if(tgs[i].r.Contains(x-0,y)||Rect(tgs[i].r.X-4,tgs[i].r.Y-4,tgs[i].r.Width+8,tgs[i].r.Height+8).Contains(x,y)){
            *tgs[i].v=!*tgs[i].v; Apply(); return 0; }
        if(page==P_HOME){
            if(Rect(472,172,210,26).Contains(x,y)){ comboOpen=true; InvalidateRect(h,NULL,FALSE); return 0; }
            if(Rect(585,210,100,26).Contains(x,y)){ PickColor(); Apply(); return 0; }
            if(Rect(408,324,288,87).Contains(x,y)){ crossOn=!crossOn; Apply(false); return 0; }
        } else if(page==P_AIM){
            if(Rect(472,284,210,30).Contains(x,y)){ cfg.offx=0; cfg.offy=0; Apply(); return 0; }
        } else if(page==P_SET){
            if(Rect(176,300,170,30).Contains(x,y)){ Defaults(); Apply(); return 0; }
        } else if(page==P_THEME){
            for(int i=0;i<6;i++) if(Rect(184+i*76,215,48,48).Contains(x,y)){ cfg.theme=i; Apply(); return 0; }
        }
        return 0; }
    case WM_MOUSEMOVE:
        if(dragIdx>=0){ Build(); if(dragIdx<(int)sls.size()){ SlSet(sls[dragIdx],(int)(GET_X_LPARAM(lp)/S)); Apply(false); } }
        return 0;
    case WM_LBUTTONUP:
        if(dragIdx>=0){ dragIdx=-1; ReleaseCapture(); Apply(true); }
        return 0;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY:
        UnregisterHotKey(h,1); UnregisterHotKey(h,2); SaveCfg(); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h,m,wp,lp);
}

int WINAPI wWinMain(HINSTANCE hi,HINSTANCE,PWSTR,int){
    HANDLE mtx=CreateMutexW(NULL,TRUE,L"NaMosca_SingleInstance");
    if(GetLastError()==ERROR_ALREADY_EXISTS) return 0;
    SetProcessDPIAware();
    GdiplusStartupInput gi; ULONG_PTR tok; GdiplusStartup(&tok,&gi,NULL);
    LoadCfg(); crossOn=cfg.startOn!=0;
    { HDC sdc=GetDC(NULL); S=GetDeviceCaps(sdc,LOGPIXELSX)/96.0f; ReleaseDC(NULL,sdc); if(S<1.f) S=1.f; }

    WNDCLASSW wc; ZeroMemory(&wc,sizeof(wc));
    wc.lpfnWndProc=WndProc; wc.hInstance=hi; wc.lpszClassName=L"NaMoscaMain";
    wc.hCursor=LoadCursor(NULL,IDC_ARROW); wc.hIcon=LoadIcon(NULL,IDI_APPLICATION);
    RegisterClassW(&wc);
    int pw=(int)(W*S), ph=(int)(H*S);
    int px=(GetSystemMetrics(SM_CXSCREEN)-pw)/2, py=(GetSystemMetrics(SM_CYSCREEN)-ph)/2;
    hMain=CreateWindowExW(WS_EX_APPWINDOW,L"NaMoscaMain",L"NaMosca",WS_POPUP|WS_MINIMIZEBOX|WS_SYSMENU,
                          px,py,pw,ph,NULL,NULL,hi,NULL);
    SetWindowRgn(hMain,CreateRoundRectRgn(0,0,pw+1,ph+1,(int)(20*S),(int)(20*S)),TRUE);

    InitOverlay(hi);
    UpdateOverlay();
    RegisterHotKey(hMain,1,MOD_NOREPEAT,VK_F6);
    RegisterHotKey(hMain,2,MOD_NOREPEAT,VK_F7);
    SetTimer(hMain,1,1000,NULL);
    ShowWindow(hMain,SW_SHOW); UpdateWindow(hMain);

    MSG msg; while(GetMessageW(&msg,NULL,0,0)>0){ TranslateMessage(&msg); DispatchMessageW(&msg); }
    if(ovBmp) DeleteObject(ovBmp);
    if(ovDC) DeleteDC(ovDC);
    GdiplusShutdown(tok);
    if(mtx) CloseHandle(mtx);
    return 0;
}
