// bl4v51_test.cpp - v0.51.0 verification:
//   1. Quit flow: BLSCR_MAINMENU -> Quit (sel=5 or BLKEY_BACK) -> BLSCR_QUIT_CONFIRM
//      - UP/DOWN/LEFT/RIGHT all toggle NO(0) <-> YES(1)
//      - OK on NO returns to Main Menu (sel=5) without firing quitApp
//      - OK on YES saves profile AND fires quitApp callback
//   2. Audio mixer + dual-mono stereo in-place expansion (Nokia E63 FP1 stereo fallback path)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "../engine/bl4app.h"
#include "../engine/bl4audio.h"

static int gFails = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("[FAIL] %s (L%d)\n", msg, __LINE__); ++gFails; } } while (0)

static bool load_file(const char* path, std::vector<u8>& out) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    out.resize((size_t)sz);
    bool ok = (fread(out.data(), 1, (size_t)sz, f) == (size_t)sz);
    fclose(f);
    return ok;
}

static void* c_alloc(void*, unsigned n) { return malloc(n); }
static void  c_free(void*, void* p) { free(p); }
static int   gQuitCalls = 0;
static int   gSaveCalls = 0;
static void  cb_quit(void*) { ++gQuitCalls; }
static void  cb_save(void*, const BLProfile*) { ++gSaveCalls; }

int main() {
    printf("=== bl4v51_test: Quit Confirm Flow + FP1 Stereo Expansion ===\n");

    // 1. Quit Confirm navigation & callbacks
    {
        std::vector<u8> guiBuf, langBuf;
        CHECK(load_file("data/gui.bgui", guiBuf), "load gui.bgui");
        CHECK(load_file("data/LangEnglish.blang", langBuf), "load LangEnglish.blang");

        BLGuiRes gr; memset(&gr, 0, sizeof(gr));
        BLLang lg; memset(&lg, 0, sizeof(lg));
        CHECK(BLGuiRes_Open(&gr, guiBuf.data(), (unsigned)guiBuf.size()), "BLGuiRes_Open");
        CHECK(BLLang_Open(&lg, langBuf.data(), (unsigned)langBuf.size()), "BLLang_Open");

        std::vector<unsigned> fb(320 * 240, 0);
        BLFontBank fbank; memset(&fbank, 0, sizeof(fbank));
        BLCanvas cv;
        BLC_Init(&cv, fb.data(), 320, 240, 480, 320, &fbank, c_alloc, c_free, 0);
        BLGuiTexPack gtex; memset(&gtex, 0, sizeof(gtex));

        BLAppCallbacks cb; memset(&cb, 0, sizeof(cb));
        cb.saveProfile = cb_save;
        cb.quitApp     = cb_quit;

        BLApp app;
        BLApp_Init(&app, &cv, &gtex, &gr, &lg, &cb, 0, 0, 0);
        app.screen = BLSCR_MAINMENU;
        app.sel = 5; // Quit item

        // Verify Main Menu renders BRUCE LEE distressed-block NGỌC SANG with ZERO white underline
        std::fill(fb.begin(), fb.end(), 0xFF102030u);
        BLApp_Render(&app);
        int titleWhitePx = 0;
        for (int y = 4; y < 32; ++y)
            for (int x = 8; x < 136; ++x)
                if (fb[y * 320 + x] == 0xFFFFFFFFu) ++titleWhitePx;
        int underlineWhitePx = 0;
        for (int x = 0; x < 140; ++x)
            if (fb[33 * 320 + x] == 0xFFFFFFFFu) ++underlineWhitePx;
        CHECK(titleWhitePx > 400, "Main Menu renders bold white distressed NGOC SANG");
        CHECK(underlineWhitePx == 0, "Main Menu NGOC SANG has ZERO underline");

        gQuitCalls = 0;
        gSaveCalls = 0;

        // Open Quit Confirm via Main Menu sel=5 + OK
        BLApp_OnKey(&app, BLKEY_OK);
        CHECK(app.screen == BLSCR_QUIT_CONFIRM, "MainMenu Quit -> BLSCR_QUIT_CONFIRM");
        CHECK(app.sel == 0, "Quit confirm defaults to NO (sel=0)");

        // UP/DOWN/LEFT/RIGHT all toggle sel 0 <-> 1
        BLApp_OnKey(&app, BLKEY_RIGHT); CHECK(app.sel == 1, "RIGHT toggles NO -> YES");
        BLApp_OnKey(&app, BLKEY_LEFT);  CHECK(app.sel == 0, "LEFT toggles YES -> NO");
        BLApp_OnKey(&app, BLKEY_DOWN);  CHECK(app.sel == 1, "DOWN toggles NO -> YES");
        BLApp_OnKey(&app, BLKEY_UP);    CHECK(app.sel == 0, "UP toggles YES -> NO");

        // OK on NO returns to Main Menu (sel=5) without quitting
        BLApp_OnKey(&app, BLKEY_OK);
        CHECK(app.screen == BLSCR_MAINMENU && app.sel == 5, "NO returns to MainMenu sel=5");
        CHECK(gQuitCalls == 0, "NO does not fire quitApp");

        // Open Quit Confirm via BACK from Main Menu, select YES via RIGHT, press OK -> save + quitApp
        BLApp_OnKey(&app, BLKEY_BACK);
        CHECK(app.screen == BLSCR_QUIT_CONFIRM && app.sel == 0, "MainMenu BACK -> BLSCR_QUIT_CONFIRM");
        BLApp_OnKey(&app, BLKEY_RIGHT);
        CHECK(app.sel == 1, "select YES via RIGHT");
        BLApp_OnKey(&app, BLKEY_OK);
        CHECK(gSaveCalls == 1, "YES saves profile before quit");
        CHECK(gQuitCalls == 1, "YES fires quitApp callback");
    }

    // 2. Dual-mono in-place stereo expansion (exact 2048 s16 = 4096 B DMA buffer)
    {
        const int KChunk = 2048;
        const int frames = KChunk >> 1;
        std::vector<s16> buf(KChunk + 4, (s16)0x5A5A);
        std::vector<s16> ref(frames, 0);

        BAMixer mix;
        BA_Init(&mix, 16000, 256, 256);
        std::vector<s16> tone(2048);
        for (int i = 0; i < 2048; ++i) tone[i] = (s16)((i * 37) & 0x3FFF);
        BA_Play(&mix, tone.data(), 2048, 16000, 256);
        BA_Render(&mix, buf.data(), frames);
        for (int i = 0; i < frames; ++i) ref[i] = buf[i];

        // Exact in-place loop from CBruceAudio::Feed()
        for (int j = frames - 1; j >= 0; --j) {
            const s16 s = buf[j];
            buf[j * 2 + 1] = s;
            buf[j * 2]     = s;
        }

        int bad = 0;
        int nonZero = 0;
        for (int i = 0; i < frames; ++i) {
            if (buf[i * 2] != ref[i] || buf[i * 2 + 1] != ref[i]) ++bad;
            if (ref[i] != 0) ++nonZero;
        }
        CHECK(nonZero > 500, "mixer produced audible samples");
        CHECK(bad == 0, "in-place stereo L=R expansion bit-exact");
        CHECK(buf[KChunk] == (s16)0x5A5A && buf[KChunk + 1] == (s16)0x5A5A, "zero buffer overrun past KChunk");
    }

    printf("RESULT: %s (fails=%d)\n", gFails == 0 ? "PASS" : "FAIL", gFails);
    return gFails == 0 ? 0 : 1;
}
