// bl4lang.h - tra chuoi ngon ngu tu .blang (tools/lang_export.py). Tro thang vao vung nho da nap.
#ifndef BL4LANG_H
#define BL4LANG_H
struct BLLang { const unsigned char* ent; unsigned n; const unsigned char* blob; };
bool        BLLang_Open(BLLang* l, const unsigned char* data, unsigned size);
const char* BLLang_Get(const BLLang* l, const char* key);   // 0 neu khong co
#endif
