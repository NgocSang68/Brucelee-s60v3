// bl4gui.h - bo giai lo xo bo cuc giao dien (port tu krm::gui::CLayout cua game goc).
// Nguon: ma may libdefault.so; doi chieu tung ham trong tools/gui_layout.py (ban Python cung nguon).
// C++98, khong STL, khong heap. Dung float (32-bit) DUNG nhu ban goc (VFP): chi chay MOT lan moi man hinh,
// khong nam trong vong ve; tren ARM11 khong co VFP thi la soft-float (cham nhung rat it lan).
#ifndef BL4GUI_H
#define BL4GUI_H

#define BLG_BORDER   0xfb0      // chi so "bien" (FindControlIndex khong thay ten)
#define BLG_MAXCTL   32
#define BLG_MAXSPR   64
#define BLG_MAXCHAIN 32
#define BLG_CHAINLEN 8          // guiSpringChain goc chi chua 8 chi so
#define BLG_MAXDEF   16

struct BLGuiSpring {            // guiSpring (0x20 byte trong ban goc)
    int   offset;               // +0x00
    int   L, R;                 // +0x04, +0x08
    unsigned char soft, d, adj, conf, placed;  // +0x0c, +0x0d, +0x0e, +0x0f, +0x10
    int   weight;               // +0x14
    float orig;                 // +0x18
    unsigned char f1c, f1d;     // +0x1c (type==2), +0x1d
};
struct BLGuiChain { int n; int idx[BLG_CHAINLEN]; };
struct BLGuiDef   { int type; int L, R; };      // TSpringDef: type 1=soft 0=hard 2=khac

struct BLGuiCtl {               // chi phan CControl ma bo giai can
    float pos[2];               // x, y   (property 2,3)
    float size[2];              // w, h   (property 4,5)
    int   hs, vs;               // GetHSpringType (property 7) / GetVSpringType (property 6)
};

struct BLGuiAxis {
    BLGuiSpring A[BLG_MAXSPR]; int nA;
    BLGuiSpring B[BLG_MAXCTL]; int nB;
    BLGuiChain  ch[BLG_MAXCHAIN]; int nCh;
    BLGuiDef    defs[BLG_MAXDEF]; int nDef;
    bool conflictB;
};
struct BLGuiLayout {
    BLGuiCtl ctl[BLG_MAXCTL]; int nCtl;
    bool noAuto;                // this+0xcc  ("no_auto_springs")
    int  dw, dh;                // this+0xc0/+0xc4 (khung thiet ke, mac dinh 480x320)
    int  curw, curh;            // this+0x10/+0x14
    BLGuiAxis ax[2];            // 0 = ngang, 1 = doc
};

// Chuan bi: dien ctl[], nCtl, noAuto, ax[0].defs/nDef (ngang), ax[1].defs/nDef (doc) roi goi BLGui_Build.
void BLGui_Init(BLGuiLayout* L, int designW, int designH);
void BLGui_Build(BLGuiLayout* L);                     // FillSpringList + FillChains cho 2 truc
void BLGui_Resize(BLGuiLayout* L, int dispW, int dispH);   // CLayout::Resize (chi chay khi kich thuoc khac)
#endif
