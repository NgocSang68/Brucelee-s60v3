# Bruce Lee S60 Engine (`v0.52.0`)

A clean-room, CPU-only 3D fighting game engine and Symbian S60v3 FP1/FP2 & Symbian Anna/Belle (ARMv6 / Nokia E72, E71, E63, 5320, N95, N82, E6-00) port written in C++98 and hand-tuned ARMv6 assembly.

> **Legal Notice / Disclaimer**
>
> This repository contains **ONLY** original, clean-room source code, build scripts, Symbian resource definitions, placeholder artwork, and PC unit/regression tests.
>
> **NO copyrighted game assets are included** (no 3D models, textures, arenas, animations, fonts, audio/music, scripts, or original icons from *Bruce Lee: Dragon Warrior*). To run the game on a Symbian S60v3 device or emulator, you must supply data files converted from your own legally owned copy of the game and place them in `E:\Data\BruceLee\`.
>
> This is an unofficial, non-commercial fan engineering project and is not affiliated with, endorsed by, or associated with Digital Legends Entertainment or Bruce Lee Enterprises.

---

## Highlights (`v0.52.0`)

- **Single `.sisx` Auto-Fit Screen Engine & S60v3 FP1 Backward Compatibility**:
  - **Landscape `320×240` (Nokia E72, E71, E63)**: keeps the exact zero-overhead `1:1` golden fast path (`BlitFrame565To16MU_ARM`, `.text.hot = 13,164 B <= 13 KB`, `0` added cycles).
  - **Native Portrait `240×320` (Nokia 5320, N95, N82, N86, E52, E51, N79...)**: full native `240×320` 3D rendering and UI (no landscape rotation), dynamic Hi-Z tile grid (`g_tileMinZ[40×40]`), dynamic horizontal-FOV camera scaling so fighters never clip off portrait edges, and unified `320×240`-faithful visual styling across all menus, comic cutscenes, HUD, Style Editor 3D, and Dev Menu.
  - **VGA `640×480` (Nokia E6-00 Symbian Anna/Belle) & other screens (`360×640`, `640×360`...)**: sharp `2×` ARMv6 assembly upscaler (`BlitRow565To16MU_2x_ARM`) for `640×480`, precomputed zero-division integer LUT scaler for arbitrary aspect ratios, plus automatic `CFbsBitmap` + `CWindowGc::BitBlt` fallback if `CDirectScreenBitmap` fails on Anna/Belle.
  - **Strict ARMv6 / S60v3 FP1 Binary Audit**: built with `-march=armv6 -mtune=arm1176jzf-s` (`0` ARMv6K-only instructions, `0` ARMv7 instructions, exact 16 FP1 ROM DLLs, `0` `libc`/`estlib`/`stdcpp`, single FP1 `[0x101F7961]` ProductID).
- **Pure CPU Software 3D Rasterizer (ARM1136JF-S / ARM1176JZF-S)**:
  - Runs natively at `320×240` or `240×320` on Symbian S60v3 (tested on real **Nokia E72-1**, 600 MHz ARM11, **zero GPU / no OpenGL ES**).
  - Hand-written ARMv6 assembly hot kernels (`BL4_HOT` `.text.hot` kept at **`12.86 KB`**, comfortably inside Nokia E72's `16 KB` L1 instruction cache).
  - Real-time skeletal skinning, affine/perspective-correct textured triangle rasterization, 4×4 tiled mipmap textures (up to `512×512` / `1024×1024`), dynamic character shadows, CPS cloth/hair physics, and animated arena scenery.
  - Real-time software audio mixer (`16 kHz` SFX + streaming BGM) via Symbian `CMdaAudioOutputStream` with S60v3 FP1/FP2 fallback chain (`16 kHz Mono` default → `16 kHz Stereo` / `22.05 / 44.1 / 48 / 8 kHz` + explicit `PCM16` FourCC & in-place stereo expansion).
- **Verified Real Nokia E72-1 Hardware Performance (measured on `v0.47.0`; identical `12.86 KB` 3D hot kernel in `v0.52.0`, Preset L1, full 320×240 + audio)**:
  - Harbour (Day / Night): **26.1 – 26.6 FPS**
  - Rooftops (Day / Night): **23.6 – 25.2 FPS**
  - Temple Yard (Day / Night): **23.5 – 24.0 FPS**
  - Market Square (Day / Night): **21.0 – 22.6 FPS**
  - Tournament Hall (Day / Night): **21.5 – 22.1 FPS**
- **Full Game Modes & Enhancements (`v0.50.0`–`v0.52.0`)**:
  - Story Mode, Arcade, Time Attack, Survival, Versus, Training (with Move List & 50-move 3D Fight Style Editor), Extras, and semi-transparent Dev Menu (built-in Auto Benchmark, Free Look / Lock Camera, live P2 character focus, persistent Intro/Outro previews, real-time FPS/profiler & audio status overlay).
  - Combat, specials, grabs, finishers, P2 complementary cameras, and combo input queue (`500 ms` idle expiry) verified against the original game logic.
  - Clean Symbian `KLeaveExit` application exit from Quit Confirm (with `Up/Down/Left/Right` toggle) and OS exit commands.
  - Multi-language UI support (English, Vietnamese, Indonesian) with uniform lining numerals (`inc/bl_digits.h`).
  - Independent Graphics Presets (`L1`–`L8`) + 3 independent toggleable effects (Shadows, CPS Hair/Belt Physics, Animated Scenery) + saved fighter Intro/Outro selections in `BLP6` profile format.

---

## Default Nokia E72 / S60v3 Controls

| Action | Default Key | Notes |
|---|---|---|
| Move / Dodge | `D-Pad` (`2`/`4`/`6`/`8`) | Tap `Left`/`Right` to dash; Hold `Back` to block |
| Punch | `5` | Hold `Down` + `5` for Low Punch |
| Kick | `*` | Hold `Down` + `*` for Low Kick |
| Confirm / Select | `Center / OK` | |
| Back / Pause | `Right Softkey` | |
| Dev Menu (in-fight) | `Call` / `#` | Auto Benchmark, Free Camera, Lock Camera, Graphics FX |

*(Keys can be remapped in Options → Controls.)*

---

## Repository Structure

```text
.
├── engine/               # Platform-independent C++98 3D engine, combat, AI, GUI, audio & ARMv6 ASM kernels
├── src/                  # Symbian S60v3 application shell (App, AppUi, Container, Audio, DirectScreenBitmap)
├── inc/                  # Headers, metadata tables, story/extras lookup tables, lining digit glyphs
├── group/                # Symbian build descriptors (bld.inf, BruceLee.mmp)
├── data/                 # Symbian UI resource definitions ONLY (BruceLee.rss, BruceLee_reg.rss)
├── gfx/                  # Clean original placeholder S60 app icon (64x64 BMP + 8-bit mask)
├── sis/                  # Symbian .pkg installer templates (Lite & optional Full)
├── test/                 # 38+ PC unit & regression tests + minimal Symbian headers stub (symstub/)
├── BruceLee_build.bat    # Windows build script for S60 3rd FP2 SDK + GCC 15.2.0 (GCC4Symbian)
├── LICENSE               # MIT License (source code only)
└── README.md
```

---

## Building for Symbian S60v3 FP1/FP2 & Anna/Belle (`.sisx`)

### Prerequisites (Windows)
1. **Symbian S60 3rd Edition FP2 SDK v1.1** (`C:\S60\devices\S60_3rd_FP2_SDK_v1.1_2`)
2. **GCC4Symbian (`arm-none-symbianelf-gcc` 15.2.0)** (`C:\gcc-15.2.0`) — or SDK's built-in GCCE 3.4.3
3. **ActivePerl / Strawberry Perl** (required by Symbian `bldmake` / `abld`)

### Build Steps
1. Open `BruceLee_build.bat` and verify the `SDK`, `GCC15`, and `PERL` paths match your environment.
2. Run `BruceLee_build.bat`.
3. Output Lite installer (~420 KB, engine binary + icon + resources only):
   - `sis\BruceLee_Lite_GCC15.sisx`

*(Note: `BruceLee_build.bat` generates a local self-signed development certificate `sis\my.key` / `sis\my.cer` automatically if none exists. Never commit `.key` / `.cer` files.)*

### Supplying Your Own Game Data (Required to Run)
1. Install `BruceLee_Lite_GCC15.sisx` on your S60v3 device (Nokia E72, E52, N95, etc.) or EKA2L1 emulator.
2. Copy your legally obtained & converted game data files (`.blm2`, `.bls`, `.bla`, `.bset`, `.rt`, `.bait`, `.bsnd`, `.bgui`, `.blang`, `.bfont`, `.bgt`, `.bin`, `mus/*.wav`) into:
   ```text
   E:\Data\BruceLee\
   ```
3. Launch **Bruce Lee** from the Applications menu.

---

## Running PC Regression Tests

The engine compiles cleanly on desktop PC with `g++` (MinGW-w64 or Linux GCC) for rapid verification and unit testing:

```bash
g++ -O2 -std=gnu++11 -Iinc -Iengine test/bl4v52_test.cpp engine/*.cpp -o bl4v52_test
```

*(Tests that load binary game assets require the user-supplied `data/` files to be present locally.)*

---

## Tiếng Việt (Tóm tắt nhanh)

- **Mã nguồn sạch 100% (Clean-room)**: Repo này chỉ chứa toàn bộ mã nguồn C++98 / ARMv6 ASM của engine 3D, lớp Symbian S60v3, bộ test PC và script build — **không chứa bất kỳ tệp tài nguyên bản quyền nào** (model 3D, map, texture, âm thanh, nhạc, font gốc hay icon gốc của game Android).
- **Tự khớp đa màn hình & tương thích FP1 (`v0.52.0`)**: 1 file `BruceLee_Lite_GCC15.sisx` duy nhất chạy chuẩn trên `320×240` ngang (Nokia E72, E71, E63), `240×320` dựng dọc nguyên bản 1:1 (Nokia 5320, N95, N82, E52...) và `640×480` VGA phóng chẵn `2×` (Nokia E6-00 Symbian Anna/Belle, có fallback `CFbsBitmap`/`BitBlt`).
- **Cách chạy trên Nokia S60v3 / Anna / Belle**:
  1. Cài bản `BruceLee_Lite_GCC15.sisx` (build từ repo này).
  2. Chép thư mục dữ liệu game hợp lệ của riêng bạn vào thẻ nhớ tại đường dẫn `E:\Data\BruceLee\`.
  3. Mở game và chơi (mặc định **Mức L1 — Siêu Mượt E72**, phím **Đấm: `5`**, **Đá: `*`**, bấm phím **Gọi** hoặc **`#`** trong trận để mở Menu Dev).

---

## License

All original source code in this repository is released under the **MIT License** — see [LICENSE](LICENSE).
