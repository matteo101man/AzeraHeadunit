/* Host functional test & Win32 GDI visual/video renderer for ui/call-cutscene.c.
 * Usage:
 *   call_cs_host.exe <outdir>            -> runs 20+ unit assertions + saves key BMP frames
 *   call_cs_host.exe <outdir> --video    -> also streams 30 fps raw BGRA frames to <outdir>/cutscene.bgra */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned int U32;
typedef unsigned short W;
typedef void *H;
#define L(s) ((const W*)L##s)

typedef struct { int x, y, z; } V3;
typedef struct { H dc, bm, old; } CACHE;
typedef struct {
 U32 magic, bytes, sequence, complete;
 U32 module, connection, call_state, field3, playback, s3, s5, slot, count;
 U32 discoverable, pending, pin, mic, audio, calls;
 U32 identity[5];
 unsigned char names[5][36];
 unsigned char address[12];
 U32 pair_ui, pin_mode;
 unsigned char firmware[24];
 unsigned char addresses[5][12];
 U32 init_done, auto_busy;
 W caller_name[48];
 unsigned char caller_number[36];
} AB_SNAP;
#define AB_SNAP_MAGIC 0x41425353u
enum { AB_ANSWER = 10, AB_HANGUP = 11, AB_MIC = 13 };
enum { GM_SFX_NONE, GM_SFX_TICK, GM_SFX_SELECT, GM_SFX_BACK, GM_SFX_OPEN };
enum { GM_ICON_ACCEPT = 1, GM_ICON_CANCEL = 2, GM_ICON_SPEAKER = 3, GM_ICON_MUTE = 4 };

static const int wave[32] = {0,6,12,18,23,27,30,31,32,31,30,27,23,18,12,6,0,-6,-12,-18,-23,-27,-30,-31,-32,-31,-30,-27,-23,-18,-12,-6};
static U32 fake_tick = 10000;
#define GetTickCount() fake_tick
static AB_SNAP bt_snap;
static U32 bt_call_state = 255, bt_call_mic = 0;
static int bt_call_ready = 1;
static int bt_owner_count = 1, bt_owner_selected = 0;
static W bt_owner_names[5][64];
static H bt_owner_thread = 0;
static U32 bt_pending_op = 0, bt_pending_arg = 0;
static int calls_sent[16], calls_arg[16], calls_n = 0;
static int last_sfx = 0;

static void bluetooth_owner_call(U32 op, U32 arg) {
 if (calls_n < 16) { calls_sent[calls_n] = (int)op; calls_arg[calls_n] = (int)arg; calls_n++; }
}
static void gm_ui_sound(U32 s) { last_sfx = (int)s; }
static void logline(const W *s) { (void)s; }
static V3 vert(int x, int y, int z) { V3 v = {x, y, z}; return v; }
static U32 rgb(int r, int g, int b) { return (U32)(r | (g << 8) | (b << 16)); }
static W *controller_copy(W *out, const W *in) { while (*in) *out++ = *in++; *out = 0; return out; }
static W *controller_number(W *out, int v) {
 W tmp[12]; int n = 0;
 do { tmp[n++] = (W)('0' + v % 10); v /= 10; } while (v);
 while (n) *out++ = tmp[--n]; *out = 0; return out;
}
static H gm_cached_gdi(int pen, U32 color, int width) {
 static H obj[2][256]; static U32 key[2][256]; static int used[2];
 U32 k = (color & 0xffffffu) | ((U32)(width & 0x7f) << 24) | (1u << 31); int i;
 for (i = 0; i < used[pen]; i++) if (key[pen][i] == k) return obj[pen][i];
 if (used[pen] < 256) {
  H o = pen ? (H)CreatePen(PS_SOLID, width, color) : (H)CreateSolidBrush(color);
  if (o) { obj[pen][used[pen]] = o; key[pen][used[pen]] = k; used[pen]++; }
  return o;
 }
 return 0;
}
static void shape(H dc, int kind, int x, int y, int w, int h, int radius, U32 color, U32 outline, int width) {
 if (kind == 0) {
  RECT r = {x, y, x + w, y + h};
  H b = gm_cached_gdi(0, color, 0);
  if (b) FillRect((HDC)dc, &r, (HBRUSH)b);
  return;
 }
 H br = gm_cached_gdi(0, color, 0), pn = gm_cached_gdi(1, outline, width);
 if (!br || !pn) return;
 HGDIOBJ ob = SelectObject((HDC)dc, br), op = SelectObject((HDC)dc, pn);
 if (kind == 1) RoundRect((HDC)dc, x, y, x + w, y + h, radius, radius);
 else Ellipse((HDC)dc, x, y, x + w, y + h);
 SelectObject((HDC)dc, op); SelectObject((HDC)dc, ob);
}
static void label(H dc, const W *text, int x, int y, int w, int h, int size, U32 color, int bold) {
 LOGFONTW f; memset(&f, 0, sizeof f);
 f.lfHeight = -size; f.lfWeight = bold ? 700 : 400; f.lfQuality = ANTIALIASED_QUALITY;
 wcscpy(f.lfFaceName, L"Comic Sans MS");
 HFONT fn = CreateFontIndirectW(&f);
 if (!fn) return;
 HGDIOBJ old = SelectObject((HDC)dc, fn);
 RECT r = {x, y, x + w, y + h};
 SetBkMode((HDC)dc, TRANSPARENT);
 SetTextColor((HDC)dc, color);
 DrawTextW((HDC)dc, (LPCWSTR)text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
 SelectObject((HDC)dc, old);
 DeleteObject(fn);
}
static void cloud(H dc, int x, int y, int size, U32 color) {
 shape(dc, 2, x, y + size / 3, size * 3, size, 0, color, color, 1);
 shape(dc, 2, x + size / 3, y, size * 3 / 2, size * 3 / 2, 0, color, color, 1);
 shape(dc, 2, x + size * 4 / 3, y + size / 5, size * 3 / 2, size * 4 / 3, 0, color, color, 1);
}
static void sparkle(H dc, int x, int y, int radius, U32 color) {
 POINT p[8] = {{x,y-radius},{x+2,y-2},{x+radius,y},{x+2,y+2},{x,y+radius},{x-2,y+2},{x-radius,y},{x-2,y-2}};
 H br = gm_cached_gdi(0, color, 0), pn = gm_cached_gdi(1, color, 1);
 if (!br || !pn) return;
 HGDIOBJ ob = SelectObject((HDC)dc, br), op = SelectObject((HDC)dc, pn);
 Polygon((HDC)dc, p, 8);
 SelectObject((HDC)dc, op); SelectObject((HDC)dc, ob);
}
static void icon_poly(H dc, POINT *p, int n, U32 color) {
 H br = gm_cached_gdi(0, color, 0), pn = gm_cached_gdi(1, color, 1);
 if (!br || !pn) return;
 HGDIOBJ ob = SelectObject((HDC)dc, br), op = SelectObject((HDC)dc, pn);
 Polygon((HDC)dc, p, n);
 SelectObject((HDC)dc, op); SelectObject((HDC)dc, ob);
}
static void gm_icon_line(H dc, int x, int y, int dx, int dy, int thick, U32 color) {
 POINT p[4]; int n = dx < 0 ? -dx : dx, m = dy < 0 ? -dy : dy, px, py;
 n = n > m ? n : m; if (!n) return; px = -dy * thick / n; py = dx * thick / n;
 p[0] = (POINT){x + px, y + py}; p[1] = (POINT){x + dx + px, y + dy + py};
 p[2] = (POINT){x + dx - px, y + dy - py}; p[3] = (POINT){x - px, y - py};
 icon_poly(dc, p, 4, color);
}
static void gm_symbol(H dc, int kind, int x, int y, int size, int enabled) {
 int c = x + size / 2, d = y + size / 2, r = size * 3 / 8;
 U32 ink = enabled ? rgb(72, 117, 171) : rgb(133, 154, 165);
 if (kind == GM_ICON_ACCEPT) { gm_icon_line(dc, c - r, d, 2 * r / 3, r, 2, ink); gm_icon_line(dc, c - r / 3, d + r, 4 * r / 3, -2 * r, 2, ink); }
 else if (kind == GM_ICON_CANCEL) { gm_icon_line(dc, c - r, d - r, 2 * r, 2 * r, 2, ink); gm_icon_line(dc, c - r, d + r, 2 * r, -2 * r, 2, ink); }
 else if (kind == GM_ICON_SPEAKER || kind == GM_ICON_MUTE) {
  POINT p[5] = {{c - r, d - r / 3}, {c - r / 3, d - r / 3}, {c + r / 3, d - r}, {c + r / 3, d + r}, {c - r, d + r / 3}};
  icon_poly(dc, p, 5, ink);
  if (kind == GM_ICON_MUTE) gm_icon_line(dc, c - r, d - r, 2 * r, 2 * r, 2, rgb(193, 92, 106));
  else gm_icon_line(dc, c + r, d - r / 2, 0, r, 2, ink);
 }
}
static int cache_create(CACHE *c, H dc, int w, int h) {
 c->dc = (H)CreateCompatibleDC((HDC)dc); if (!c->dc) return 0;
 c->bm = (H)CreateCompatibleBitmap((HDC)dc, w, h); if (!c->bm) { DeleteDC((HDC)c->dc); c->dc = 0; return 0; }
 c->old = (H)SelectObject((HDC)c->dc, c->bm); return 1;
}
static void cache_free(CACHE *c) {
 if (c->dc) { SelectObject((HDC)c->dc, c->old); DeleteObject(c->bm); DeleteDC((HDC)c->dc); }
 c->dc = c->bm = c->old = 0;
}

#define CreateDIBSection(a,b,c,d,e,f) CreateDIBSection((a),(const BITMAPINFO*)(b),(c),(d),(e),(f))
#include "../ui/call-cutscene.c"
#undef CreateDIBSection

/* Realistic G Market Page 1 stand-in so the video shows the exact Page 1 -> Cutscene -> Page 1 transition */
static void draw_fake_home_page(HDC dc) {
 int y, i;
 static const W *pills[3] = {L("FM"), L("Bluetooth"), L("USB")};
 for (y = 0; y < 480; y += 8) {
  U32 sky = y < 240 ? rgb(160, 212, 234) : rgb(160 + (y - 240) * 62 / 240, 212 + (y - 240) * 19 / 240, 234 + (y - 240) * 4 / 240);
  shape(dc, 0, 0, y, 800, 8, 0, sky, sky, 1);
 }
 cloud(dc, 198, 344, 46, rgb(239, 248, 246));
 cloud(dc, 640, 344, 46, rgb(239, 248, 246));
 sparkle(dc, 291, 98, 7, rgb(235, 253, 255));
 sparkle(dc, 698, 320, 6, rgb(255, 255, 250));
 for (i = 0; i < 3; i++) {
  int yy = 40 + i * 82, act = (i == 1);
  if (act) shape(dc, 1, 30, yy - 6, 172, 76, 68, rgb(179, 251, 250), rgb(179, 251, 250), 1);
  shape(dc, 1, 37, yy + 6, 160, 64, 64, rgb(110, 160, 197), rgb(110, 160, 197), 1);
  shape(dc, 1, 36, yy, 160, 64, 64, act ? rgb(193, 246, 246) : rgb(182, 213, 240), rgb(72, 117, 171), 2);
  shape(dc, 1, 41, yy + 5, 150, 28, 30, act ? rgb(219, 255, 253) : rgb(216, 236, 250), act ? rgb(219, 255, 253) : rgb(216, 236, 250), 1);
  label(dc, pills[i], 36, yy - 1, 160, 64, i == 1 ? 22 : 30, rgb(29, 61, 99), 0);
 }
 cs_draw_gmarket_text(dc, L("FM 101.5"), 230, 100, 520, 96, 68, rgb(255, 254, 239), rgb(23, 111, 183), rgb(99, 164, 192));
 label(dc, L("15:36"), 660, 18, 120, 40, 30, rgb(29, 61, 99), 1);
 /* Bottom G Market puffy nav bar */
 for (i = 0; i < 5; i++) {
  int x = 24 + i * 152, sel = (i == 0);
  shape(dc, 1, x + 1, 427, 142, 46, 30, rgb(110, 160, 197), rgb(110, 160, 197), 1);
  shape(dc, 1, x, 424, 144, 46, 30, sel ? rgb(249, 232, 189) : rgb(193, 246, 246), rgb(72, 117, 171), 2);
  shape(dc, 1, x + 5, 428, 134, 20, 24, sel ? rgb(255, 249, 224) : rgb(227, 255, 251), sel ? rgb(255, 249, 224) : rgb(227, 255, 251), 1);
 }
}

static void save_bmp(const char *path, void *bits, int w, int h) {
 FILE *f = fopen(path, "wb");
 if (!f) { fprintf(stderr, "cannot open %s\n", path); return; }
 BITMAPFILEHEADER fh; BITMAPINFOHEADER ih;
 memset(&fh, 0, sizeof fh); memset(&ih, 0, sizeof ih);
 fh.bfType = 0x4D42;
 fh.bfOffBits = sizeof fh + sizeof ih;
 fh.bfSize = fh.bfOffBits + (DWORD)(w * h * 4);
 ih.biSize = sizeof ih; ih.biWidth = w; ih.biHeight = -h; ih.biPlanes = 1; ih.biBitCount = 32;
 fwrite(&fh, sizeof fh, 1, f);
 fwrite(&ih, sizeof ih, 1, f);
 fwrite(bits, (size_t)(w * h * 4), 1, f);
 fclose(f);
}

static int weq(const W *a, const W *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int fails = 0;
#define CHECK(cond, msg) do { if (!(cond)) { fails++; printf("FAIL: %s\n", msg); } else printf("PASS: %s\n", msg); } while (0)

static void emit_frame(HDC dc, void *bits, FILE *vf) {
 if (!gm_call_cs_active() || cs_state == CS_OUTRO_OPEN || cs_capture_needed) draw_fake_home_page(dc);
 if (gm_call_cs_active()) gm_call_cs_draw(dc);
 if (vf) fwrite(bits, 800 * 480 * 4, 1, vf);
}

int main(int argc, char **argv) {
 const char *outdir = argc > 1 ? argv[1] : ".";
 int make_video = (argc > 2 && strcmp(argv[2], "--video") == 0);
 HDC scr = GetDC(0);
 BITMAPINFO bi; memset(&bi, 0, sizeof bi);
 bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
 bi.bmiHeader.biWidth = 800; bi.bmiHeader.biHeight = -480;
 bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
 void *bits = 0;
 HBITMAP bm = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, &bits, 0, 0);
 HDC dc = CreateCompatibleDC(scr);
 HGDIOBJ old = SelectObject(dc, bm);
 char path[512];

 /* Connected Bluetooth phone name (vehicle user) */
 bt_owner_count = 1; bt_owner_selected = 0;
 controller_copy(bt_owner_names[0], L("Matteo's iPhone"));

 /* ---- 1. Functional tests ---- */
 bt_snap.magic = AB_SNAP_MAGIC;
 controller_copy(bt_snap.caller_name, L("Mom"));
 strcpy((char *)bt_snap.caller_number, "555-0142");
 bt_call_ready = 1; bt_call_state = 4; calls_n = 0;
 gm_call_cs_poll(fake_tick);
 CHECK(cs_state == CS_INTRO_CLOSE && !cs_demo, "incoming call auto-triggers CS_INTRO_CLOSE");
 CHECK(weq(cs_caller_name, L("Mom")), "caller name uses real known caller name");
 CHECK(weq(cs_user_name, L("Matteo's iPhone")), "vehicle user name uses connected Bluetooth phone name");

 draw_fake_home_page(dc); gm_call_cs_draw(dc);
 fake_tick += 240; gm_call_cs_poll(fake_tick); gm_call_cs_draw(dc);
 snprintf(path, sizeof path, "%s/01_intro_close.bmp", outdir); save_bmp(path, bits, 800, 480);

 fake_tick += 220; gm_call_cs_poll(fake_tick); CHECK(cs_state == CS_INTRO_HOLD, "CS_INTRO_HOLD");
 fake_tick += 160; gm_call_cs_poll(fake_tick); CHECK(cs_state == CS_INTRO_OPEN, "CS_INTRO_OPEN");
 fake_tick += 500; gm_call_cs_poll(fake_tick); CHECK(cs_state == CS_RINGING, "CS_RINGING");
 fake_tick = (fake_tick / 1450u) * 1450u + 180u;
 gm_call_cs_draw(dc);
 snprintf(path, sizeof path, "%s/03_ringing_snooze.bmp", outdir); save_bmp(path, bits, 800, 480);

 CHECK(gm_call_cs_tap(250, 395) == 1, "Accept tap consumed");
 CHECK(cs_state == CS_ACCEPT_WAKE && calls_n == 1 && calls_sent[0] == AB_ANSWER, "Accept sends AB_ANSWER");
 bt_call_state = 0;
 fake_tick += 150; gm_call_cs_poll(fake_tick); gm_call_cs_draw(dc);
 snprintf(path, sizeof path, "%s/04_accept_wake.bmp", outdir); save_bmp(path, bits, 800, 480);
 fake_tick += 660; gm_call_cs_poll(fake_tick); gm_call_cs_draw(dc);
 snprintf(path, sizeof path, "%s/05_accept_pickup_ear.bmp", outdir); save_bmp(path, bits, 800, 480);

 fake_tick += 200; gm_call_cs_poll(fake_tick); CHECK(cs_state == CS_ACTIVE_PORTRAITS_IN, "CS_ACTIVE_PORTRAITS_IN");
 fake_tick += 450; gm_call_cs_poll(fake_tick); CHECK(cs_state == CS_ACTIVE, "CS_ACTIVE");
 fake_tick += 4000; gm_call_cs_poll(fake_tick); gm_call_cs_draw(dc);
 snprintf(path, sizeof path, "%s/06_active_portraits.bmp", outdir); save_bmp(path, bits, 800, 480);

 /* Tapping old Mute region does nothing; centered Hang up ends call! */
 gm_call_cs_tap(200, 395);
 CHECK(cs_state == CS_ACTIVE && calls_n == 1, "removed Mute area ignores taps");
 gm_call_cs_tap(400, 395);
 CHECK(cs_state == CS_HANGUP_PORTRAITS && calls_n == 2 && calls_sent[1] == AB_HANGUP, "centered Hang up sends AB_HANGUP");
 bt_call_state = 255;
 fake_tick += 420; gm_call_cs_poll(fake_tick); CHECK(cs_state == CS_HANGUP_PUTDOWN, "CS_HANGUP_PUTDOWN");
 fake_tick += 740; gm_call_cs_poll(fake_tick); CHECK(cs_state == CS_OUTRO_CLOSE, "CS_OUTRO_CLOSE");
 fake_tick += 420; gm_call_cs_poll(fake_tick); CHECK(cs_state == CS_OUTRO_HOLD, "CS_OUTRO_HOLD");
 fake_tick += 140; gm_call_cs_poll(fake_tick); CHECK(cs_state == CS_OUTRO_OPEN, "CS_OUTRO_OPEN");
 fake_tick += 450; gm_call_cs_poll(fake_tick); CHECK(cs_state == CS_IDLE, "returns to CS_IDLE");

 /* Unknown caller fallback */
 bt_snap.caller_name[0] = 0; bt_snap.caller_number[0] = 0;
 bt_call_state = 4; gm_call_cs_poll(fake_tick);
 CHECK(weq(cs_caller_name, L("Unknown Caller")), "unknown caller falls back to Unknown Caller");
 cs_state = CS_IDLE; bt_call_state = 255; cs_last_seen_bt_state = 255;

 /* ---- 2. Full 30 FPS video capture of BOTH Accept->Hangup AND Decline flows ---- */
 if (make_video) {
  FILE *vf;
  int f;
  snprintf(path, sizeof path, "%s/cutscene.bgra", outdir);
  vf = fopen(path, "wb");
  if (vf) {
   fake_tick = 20000;
   /* Part A: Page 1 idle -> Incoming Call ("Mom") -> Accept -> Active Call -> Hang up -> Back to Page 1 */
   for (f = 0; f < 18; f++) { fake_tick += 33; emit_frame(dc, bits, vf); }
   controller_copy(bt_snap.caller_name, L("Mom"));
   strcpy((char *)bt_snap.caller_number, "555-0142");
   bt_call_state = 4; gm_call_cs_poll(fake_tick);
   for (f = 0; f < 108; f++) { /* intro close+hold+open (~32f) + ~2.5s ringing */
    fake_tick += 33; gm_call_cs_poll(fake_tick); emit_frame(dc, bits, vf);
   }
   /* Tap Accept! */
   gm_call_cs_tap(250, 395); bt_call_state = 0;
   for (f = 0; f < 126; f++) { /* wake+pickup (~30f) + portraits in (~13f) + ~2.7s active call */
    fake_tick += 33; gm_call_cs_poll(fake_tick); emit_frame(dc, bits, vf);
   }
   /* Tap centered Hang up! */
   gm_call_cs_tap(400, 395); bt_call_state = 255;
   for (f = 0; f < 86; f++) { /* portraits close + putdown + outro shutters + return to Home */
    fake_tick += 33; gm_call_cs_poll(fake_tick); emit_frame(dc, bits, vf);
   }

   /* Part B: Brief beat on Home -> Second Incoming Call ("Unknown Caller") -> Decline -> Back to Page 1 */
   for (f = 0; f < 22; f++) { fake_tick += 33; emit_frame(dc, bits, vf); }
   bt_snap.caller_name[0] = 0; bt_snap.caller_number[0] = 0;
   bt_call_state = 4; gm_call_cs_poll(fake_tick);
   for (f = 0; f < 90; f++) { /* intro + ~1.9s ringing */
    fake_tick += 33; gm_call_cs_poll(fake_tick); emit_frame(dc, bits, vf);
   }
   /* Tap Decline! */
   gm_call_cs_tap(545, 395); bt_call_state = 255;
   for (f = 0; f < 96; f++) { /* grumpy wake + quick pickup + CLACK slam + outro shutters + back to Home */
    fake_tick += 33; gm_call_cs_poll(fake_tick); emit_frame(dc, bits, vf);
   }
   fclose(vf);
   printf("Rendered 546 raw 30fps video frames\n");
  }
 }

 gm_call_cs_release();
 SelectObject(dc, old); DeleteObject(bm); DeleteDC(dc); ReleaseDC(0, scr);
 printf("%d failure(s)\n", fails);
 return fails ? 1 : 0;
}
