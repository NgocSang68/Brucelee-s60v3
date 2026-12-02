// bl4guires.h - doc data/gui.bgui (xem tools/gui_export.py). C++98, khong heap: tro thang vao vung nho da nap.
#ifndef BL4GUIRES_H
#define BL4GUIRES_H
enum { BLGN_STR = 0, BLGN_INT = 1, BLGN_FLOAT = 2, BLGN_DICT = 3, BLGN_LIST = 4, BLGN_TUPLE = 5, BLGN_NONE = 255 };

struct BLGuiRes {
    const unsigned char* base; unsigned size;
    unsigned nStr, nFile;
    const unsigned char* strOffs; const unsigned char* strBlob;
    const unsigned char* dir; const unsigned char* tree;
};
struct BLGNode { const unsigned char* p; };        // p == 0: khong co

bool        BLGuiRes_Open(BLGuiRes* r, const unsigned char* data, unsigned size);
const char* BLGuiRes_Str(const BLGuiRes* r, unsigned idx);
bool        BLGuiRes_Find(const BLGuiRes* r, const char* name, BLGNode* out);   // vd "mainmenu"
int         BLGuiRes_Type(const BLGNode& n);                                   // BLGN_*
int         BLGuiRes_Count(const BLGNode& n);                                  // dict/list/tuple
BLGNode     BLGuiRes_Get(const BLGuiRes* r, const BLGNode& dict, const char* key);   // BLGN_NONE neu khong co
BLGNode     BLGuiRes_At(const BLGNode& n, int i);                              // list/tuple
BLGNode     BLGuiRes_DictAt(const BLGuiRes* r, const BLGNode& dict, int i, const char** key);
const char* BLGuiRes_AsStr(const BLGuiRes* r, const BLGNode& n);               // 0 neu khong phai chuoi
float       BLGuiRes_AsReal(const BLGNode& n);                                 // AsReal goc: int->float, float; khac -> 0
unsigned    BLGuiRes_Skip(const BLGNode& n);                                   // so byte cua nut (noi bo)
#endif
