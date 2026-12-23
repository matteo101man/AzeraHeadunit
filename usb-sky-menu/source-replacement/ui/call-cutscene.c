/* Cartoony 3D K.K. Slider Incoming Call Cutscene (800x480, integer-only).
 *
 * Styled natively to match G Market Page 1:
 *  - Same sky-blue gradient backdrop, drifting fluffy clouds, twinkling sparkles,
 *    and glossy puffy Aero-style pills (rgb(72,117,171) outlines, soft sky shadows).
 *  - Exact same 3D K.K. Slider model, proportions, warm-cream shading, and projection
 *    as kk_mesh() on Page 1 (sitting on a 3D swivel office chair at a clean studio desk).
 *  - Cleanly sculpted 3D old-school red rotary desk phone (curved body, rotary dial,
 *    smooth arched handset + speaker caps, coiled cord).
 *
 * Performance & stability architecture (single-core ARMv4T / WinCE):
 *  - Pre-renders static sky + office chair + K.K. lower body + warm-wood desk once into
 *    cs_static_bg, plus a 164x92 static phone patch (cs_phone_still) so live frames only
 *    rasterize moving objects (~140-250 backface-culled triangles total).
 *  - 2D screen-space backface culling + bounding-box clip + precomputed trig per part +
 *    Shell sort + 32-bit Q16 fixed-point scanline rasterizer (zero 64-bit divisions).
 *  - Frozen desk backdrop captured once into cs_prev_snap during CS_ACTIVE_* so zero 3D
 *    desk geometry is rasterized behind active-call portraits; CS_OUTRO_OPEN snapshots
 *    scene() once instead of re-rendering every frame.
 *  - Automatic bitmap release (gm_call_cs_release) on every return to CS_IDLE.
 *  - Quantized snooze-Z font sizes (18, 24, 30) and cached GDI polygon helper with safe
 *    fallback so font_cached_face() and gm_cached_gdi() are never exhausted or dropped.
 *  - Foreground/background OEM-BT focus handling, stale-BT recovery, and ring timeout so
 *    the cutscene can never freeze or get stuck after OEM BT interrupts. */
#ifndef GM_CALL_CUTSCENE_C
#define GM_CALL_CUTSCENE_C

enum {
 CS_IDLE = 0,
 CS_INTRO_CLOSE,
 CS_INTRO_HOLD,
 CS_INTRO_OPEN,
 CS_RINGING,
 CS_ACCEPT_WAKE,
 CS_ACTIVE_PORTRAITS_IN,
 CS_ACTIVE,
 CS_DECLINE_ANIM,
 CS_HANGUP_PORTRAITS,
 CS_HANGUP_PUTDOWN,
 CS_OUTRO_CLOSE,
 CS_OUTRO_HOLD,
 CS_OUTRO_OPEN
};

#define CS_BAR_H    44
#define CS_STAGE_W  800
#define CS_STAGE_H  (480 - CS_BAR_H * 2)  /* 392 */
#define CS_MAX_TRI  640

/* Bounding box of resting red phone base in stage coordinates (800x392) */
#define CS_PHONE_X  412
#define CS_PHONE_Y  160
#define CS_PHONE_W  164
#define CS_PHONE_H  92

typedef struct { POINT p[3]; int depth, color; } CS_TRI;

/* 24-color flat-shaded 3D palette:
 * 0..5 are IDENTICAL to scene.c colors[0..5] so K.K. Slider matches Page 1 pixel-for-pixel. */
static const unsigned char cs_pal[24][3] = {
 /* 0..3: Exact Page 1 K.K. Slider fur tones */
 {251,247,229}, {226,223,210}, {195,197,186}, {161,166,157},
 /* 4..5: Exact Page 1 K.K. ink / brows / eyes / nose */
 {41,36,34},    {21,21,23},
 /* 6..9: Sculpted glossy retro Red Phone (bright highlight, cherry red, rich crimson, deep shadow) */
 {250,96,92},   {226,42,46},   {184,26,34},   {128,16,24},
 /* 10..12: Rotary dial cream, dial rim, brushed chrome */
 {254,250,236}, {224,218,200}, {210,226,238},
 /* 13..15: G Market sky-navy office chair cushion & base */
 {112,164,208}, {76,122,174},  {46,82,126},
 /* 16..18: Warm honey-wood desk (harmonizes with Page 1 guitar wood tones) */
 {236,192,118}, {204,146,74},  {152,96,44},
 /* 19..21: Mouth interior, eye highlight white, sky shadow/trim */
 {166,76,68},   {255,255,255}, {152,188,210},
 /* 22..23: Phone cord dark crimson, chrome shadow */
 {98,18,26},    {146,168,188}
};

/* Cutscene state */
static int cs_state = CS_IDLE;
static int cs_demo;
static U32 cs_phase_at;
static U32 cs_call_connected_at;
static U32 cs_last_seen_bt_state = 255u;
static U32 cs_cooldown_until;
static U32 cs_bt_last_fresh_at;
static U32 cs_bg_since;
static U32 cs_last_paint_at;
static int cs_dirty;
static int cs_capture_needed;
static int cs_active_bg_ready;
static int cs_static_ready;
static W cs_caller_name[64];
static W cs_caller_sub[40];
static W cs_user_name[64];

/* Offscreen caches (all freed automatically upon returning to CS_IDLE) */
static CACHE cs_prev_snap;    /* 800x480: intro/outro page snapshot & frozen active-call desk backdrop */
static CACHE cs_static_bg;    /* 800x392: sky + chair + K.K. lower body + warm-wood desk */
static CACHE cs_phone_still;  /* 164x92:  resting red phone base baked on cs_static_bg */
static H cs_dib_dc, cs_dib_bm, cs_dib_old;
static void *cs_dib_px;
static int cs_dib_failed, cs_dib_deep;
static unsigned short cs_pal565[24];
static U32 cs_pal888[24];

/* 3D rasterizer working state */
static CS_TRI cs_tris[CS_MAX_TRI];
static int cs_nt;
/* Projection camera parameters (defaults match Page 1 kk_mesh: scale 620, d 420, y_tilt 90) */
static int cs_cam_cx = 400, cs_cam_cy = 186, cs_cam_scale = 620, cs_cam_turn = 34;
static int cs_clip_x0 = 0, cs_clip_y0 = 0, cs_clip_x1 = CS_STAGE_W - 1, cs_clip_y1 = CS_STAGE_H - 1;
/* Optional rounded-corner clip for K.K. portrait card (radius 8) */
static int cs_rc_on, cs_rc_x0, cs_rc_y0, cs_rc_x1, cs_rc_y1;
static const unsigned char cs_rc_ins[8] = {6, 4, 3, 2, 1, 1, 0, 0};
/* Head transform matching scene.c triangle() head_part pivot (precomputed trig!) */
static int cs_h_on, cs_h_ox, cs_h_oy, cs_h_oz;
static int cs_h_cy, cs_h_sy, cs_h_cp, cs_h_sp, cs_h_cr, cs_h_sr;
/* Local object transform (phone bounce/tilt or held handset; precomputed trig!) */
static int cs_o_on, cs_o_dx, cs_o_dy, cs_o_dz;
static int cs_o_cy, cs_o_sy, cs_o_cp, cs_o_sp, cs_o_cr, cs_o_sr;

/* ---- Integer math helpers (freestanding, zero libc/libm) ---- */
static int cs_clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int cs_lerp(int a, int b, int t256) { return a + (b - a) * t256 / 256; }
static int cs_ease_in(int t256) { t256 = cs_clamp(t256, 0, 256); return t256 * t256 / 256; }
static int cs_ease_out(int t256) { int inv; t256 = cs_clamp(t256, 0, 256); inv = 256 - t256; return 256 - inv * inv / 256; }
static int cs_ease_inout(int t256) {
 t256 = cs_clamp(t256, 0, 256);
 return t256 < 128 ? (t256 * t256) / 128 : 256 - ((256 - t256) * (256 - t256)) / 128;
}
static int cs_ease_back(int t256) {
 int inv;
 t256 = cs_clamp(t256, 0, 256);
 inv = 256 - t256;
 return 256 - (inv * inv * (512 - 3 * t256)) / (256 * 256);
}
static int cs_sin256(int deg_1024) {
 U32 p = (U32)(deg_1024 & 1023);
 U32 idx = p >> 5, f = p & 31;
 int a = wave[idx & 31], b = wave[(idx + 1) & 31];
 return (a * (int)(32 - f) + b * (int)f) / 4;
}
static int cs_cos256(int deg_1024) { return cs_sin256(deg_1024 + 256); }
/* Overflow-safe periodic phase in [0..1023] (safe past 49-day U32 tick wrap!) */
static int cs_phase1024(U32 now, U32 period) { return (int)(((now % period) * 1024u) / period); }
/* Overflow-safe progress in [0..256] */
static int cs_prog256(U32 age, U32 dur) { return age >= dur ? 256 : (int)((age * 256u) / dur); }

static void cs_head_begin(int ox, int oy, int oz, int yaw, int pitch, int roll) {
 cs_h_on = 1;
 cs_h_ox = ox; cs_h_oy = oy; cs_h_oz = oz;
 cs_h_cy = cs_cos256(yaw);   cs_h_sy = cs_sin256(yaw);
 cs_h_cp = cs_cos256(pitch); cs_h_sp = cs_sin256(pitch);
 cs_h_cr = cs_cos256(roll);  cs_h_sr = cs_sin256(roll);
}
static void cs_obj_begin(int dx, int dy, int dz, int yaw, int pitch, int roll) {
 cs_o_on = 1;
 cs_o_dx = dx; cs_o_dy = dy; cs_o_dz = dz;
 cs_o_cy = cs_cos256(yaw);   cs_o_sy = cs_sin256(yaw);
 cs_o_cp = cs_cos256(pitch); cs_o_sp = cs_sin256(pitch);
 cs_o_cr = cs_cos256(roll);  cs_o_sr = cs_sin256(roll);
}

static int cs_is_foreground(void) {
 return app && IsWindow(app) && IsWindowVisible(app) && GetForegroundWindow() == app;
}

static void gm_call_cs_release(void);

static void cs_set_state(int st, U32 now) {
 cs_state = st;
 cs_phase_at = now;
 cs_dirty = 1;
 if (st != CS_INTRO_CLOSE && st != CS_OUTRO_OPEN) cs_capture_needed = 0;
 if (st == CS_ACTIVE_PORTRAITS_IN) cs_active_bg_ready = 0;
 if (st == CS_OUTRO_OPEN) cs_capture_needed = 1;
}

static void cs_finish_idle(U32 now) {
 cs_state = CS_IDLE;
 cs_phase_at = now;
 cs_capture_needed = 0;
 cs_active_bg_ready = 0;
 cs_bg_since = 0;
 cs_last_paint_at = 0;
 cs_dirty = 0;
 gm_call_cs_release();
}

/* ---- Cached GDI Polygon & Sparkle Helpers (zero GWES handle churn, never drops) ---- */
static void cs_poly(H dc, const POINT *p, int n, U32 color) {
 H br = gm_cached_gdi(0, color, 0), pn = gm_cached_gdi(1, color, 1), tb = 0, tp = 0, ob, op;
 if (!br) br = tb = CreateSolidBrush(color);
 if (!pn) pn = tp = CreatePen(0, 1, color);
 if (br && pn) {
  ob = SelectObject(dc, br); op = SelectObject(dc, pn);
  Polygon(dc, (POINT *)p, n);
  SelectObject(dc, op); SelectObject(dc, ob);
 }
 if (tp) DeleteObject(tp);
 if (tb) DeleteObject(tb);
}

static void cs_sparkle(H dc, int x, int y, int r, U32 color) {
 POINT p[8] = {
  {x, y - r}, {x + 2, y - 2}, {x + r, y}, {x + 2, y + 2},
  {x, y + r}, {x - 2, y + 2}, {x - r, y}, {x - 2, y - 2}
 };
 cs_poly(dc, p, 8, color);
}

static void cs_line(H dc, int x, int y, int dx, int dy, int thick, U32 color) {
 int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, n = ax > ay ? ax : ay, px, py;
 POINT p[4];
 if (!n) return;
 px = -dy * thick / n; py = dx * thick / n;
 p[0].x = x + px;      p[0].y = y + py;
 p[1].x = x + dx + px; p[1].y = y + dy + py;
 p[2].x = x + dx - px; p[2].y = y + dy - py;
 p[3].x = x - px;      p[3].y = y - py;
 cs_poly(dc, p, 4, color);
}

/* ---- Caller & Vehicle User Name Formatting ---- */
static void cs_format_user_name(void) {
 int i = 0;
 cs_user_name[0] = 0;
 if (bt_owner_selected >= 0 && bt_owner_selected < bt_owner_count && bt_owner_names[bt_owner_selected][0]) {
  for (i = 0; i < 63 && bt_owner_names[bt_owner_selected][i]; i++) cs_user_name[i] = bt_owner_names[bt_owner_selected][i];
  cs_user_name[i] = 0;
 }
 if (!cs_user_name[0]) controller_copy(cs_user_name, cs_demo ? L("My Phone") : L("Driver"));
}

static void cs_format_caller(void) {
 int i = 0, n = 0;
 cs_format_user_name();
 cs_caller_name[0] = 0;
 cs_caller_sub[0] = 0;
 if (cs_demo) {
  controller_copy(cs_caller_name, L("Incoming Caller"));
  controller_copy(cs_caller_sub, L("555-0199"));
  return;
 }
 if (bt_snap.magic == AB_SNAP_MAGIC) {
  for (i = 0; i < 47 && bt_snap.caller_name[i]; i++) {
   W ch = bt_snap.caller_name[i];
   if (ch >= 32 && ch != 127) cs_caller_name[n++] = ch;
  }
  while (n > 0 && cs_caller_name[n - 1] == ' ') n--;
  cs_caller_name[n] = 0;
  n = 0;
  for (i = 0; i < 33 && bt_snap.caller_number[i]; i++) {
   unsigned char ch = bt_snap.caller_number[i];
   if (ch >= 32 && ch < 127) cs_caller_sub[n++] = (W)ch;
  }
  while (n > 0 && cs_caller_sub[n - 1] == ' ') n--;
  cs_caller_sub[n] = 0;
 }
 if (!cs_caller_name[0] && cs_caller_sub[0]) {
  controller_copy(cs_caller_name, cs_caller_sub);
  cs_caller_sub[0] = 0;
 }
 if (!cs_caller_name[0]) controller_copy(cs_caller_name, L("Unknown Caller"));
}

/* ---- Live Bluetooth Call State Helper ---- */
static U32 cs_bt_call_state(U32 now) {
 if (bt_call_ready && (U32)(now - bt_call_at) <= 4000u) {
  if (bt_route_state_ready && (U32)(now - bt_route_state_at) <= 4000u && bt_route_connection != 1u) return 255u;
  return bt_call_state;
 }
 if (bt_route_state_ready && (U32)(now - bt_route_state_at) <= 4000u) {
  if (bt_route_connection != 1u) return 255u;
  return bt_route_call_state;
 }
 return 0xfffffffeu;
}

/* ---- Public API ---- */
static int gm_call_cs_active(void) { return cs_state != CS_IDLE; }

static int gm_call_cs_needs_anim(void) {
 U32 step;
 if (cs_state == CS_IDLE) return 0;
 if (cs_dirty || cs_capture_needed) return 1;
 if (cs_state == CS_INTRO_HOLD || cs_state == CS_OUTRO_HOLD) return 0;
 step = (cs_state == CS_ACTIVE) ? 40u : 33u;
 return (U32)(GetTickCount() - cs_last_paint_at) >= step;
}

static void gm_call_cs_start(int demo, U32 now) {
 int fg;
 if (cs_state != CS_IDLE) return;
 cs_demo = demo ? 1 : 0;
 cs_call_connected_at = 0;
 cs_bt_last_fresh_at = now;
 cs_last_paint_at = 0;
 cs_active_bg_ready = 0;
 cs_format_caller();
 fg = cs_demo || cs_is_foreground();
 if (fg) {
  cs_bg_since = 0;
  cs_capture_needed = 1;
  cs_set_state(CS_INTRO_CLOSE, now);
 } else {
  /* OEM BT popup already stole focus: track silently without allocating bitmaps or capturing */
  cs_bg_since = now | 1u;
  cs_capture_needed = 0;
  cs_set_state(CS_RINGING, now);
 }
 if (cs_demo) gm_ui_sound(GM_SFX_OPEN);
 logline(demo ? L("Call cutscene: preview started.") : L("Call cutscene: incoming call interrupt."));
}

static void gm_call_cs_on_activate(int active, U32 now) {
 if (cs_state == CS_IDLE) return;
 if (!active) {
  if (!cs_bg_since) cs_bg_since = now | 1u;
  cs_capture_needed = 0;
  return;
 }
 cs_bg_since = 0;
 cs_capture_needed = 0;
 if (!cs_demo) {
  U32 cur_st = cs_bt_call_state(now);
  if (cur_st == 255u) {
   logline(L("Call cutscene: call ended while hidden; returning to menu."));
   cs_finish_idle(now);
   return;
  }
  if (cur_st == 0u && (cs_state == CS_INTRO_CLOSE || cs_state == CS_INTRO_HOLD || cs_state == CS_INTRO_OPEN || cs_state == CS_RINGING)) {
   if (!cs_call_connected_at) cs_call_connected_at = now;
   cs_set_state(CS_ACTIVE, now);
  } else if ((cur_st == 4u || cur_st == 5u) && (cs_state == CS_INTRO_CLOSE || cs_state == CS_INTRO_HOLD || cs_state == CS_INTRO_OPEN)) {
   cs_set_state(CS_RINGING, now);
  }
 }
 cs_dirty = 1;
}

static void gm_call_cs_release(void) {
 cache_free(&cs_prev_snap);
 cache_free(&cs_static_bg);
 cache_free(&cs_phone_still);
 if (cs_dib_dc) {
  if (cs_dib_old) SelectObject(cs_dib_dc, cs_dib_old);
  if (cs_dib_bm) DeleteObject(cs_dib_bm);
  DeleteDC(cs_dib_dc);
 }
 cs_dib_dc = cs_dib_bm = cs_dib_old = 0;
 cs_dib_px = 0;
 cs_dib_failed = 0;
 cs_static_ready = 0;
 cs_active_bg_ready = 0;
}

/* ---- 3D Projection, Backface Culling & Fixed-Point Rasterizer ---- */
static void cs_tri(V3 a, V3 b, V3 c, int color) {
 CS_TRI tmp;
 V3 v[3];
 int i, cross, minx, maxx, miny, maxy;
 if (cs_nt >= CS_MAX_TRI) return;
 v[0] = a; v[1] = b; v[2] = c;
 tmp.depth = 0;
 tmp.color = color;
 for (i = 0; i < 3; i++) {
  int x = v[i].x, y = v[i].y, z = v[i].z, d, rx, rz;
  if (cs_h_on) {
   int hx = x - cs_h_ox, hy = y - cs_h_oy, hz = z - cs_h_oz;
   int r1x = (hx * cs_h_cr - hy * cs_h_sr) / 256, r1y = (hx * cs_h_sr + hy * cs_h_cr) / 256;
   int p1y = (r1y * cs_h_cp - hz * cs_h_sp) / 256, p1z = (r1y * cs_h_sp + hz * cs_h_cp) / 256;
   int y1x = (r1x * cs_h_cy + p1z * cs_h_sy) / 256, y1z = (p1z * cs_h_cy - r1x * cs_h_sy) / 256;
   x = cs_h_ox + y1x; y = cs_h_oy + p1y; z = cs_h_oz + y1z;
  }
  if (cs_o_on) {
   int r1x = (x * cs_o_cr - y * cs_o_sr) / 256, r1y = (x * cs_o_sr + y * cs_o_cr) / 256;
   int p1y = (r1y * cs_o_cp - z * cs_o_sp) / 256, p1z = (r1y * cs_o_sp + z * cs_o_cp) / 256;
   int y1x = (r1x * cs_o_cy + p1z * cs_o_sy) / 256, y1z = (p1z * cs_o_cy - r1x * cs_o_sy) / 256;
   x = y1x + cs_o_dx; y = p1y + cs_o_dy; z = y1z + cs_o_dz;
  }
  /* Exact Page 1 kk_mesh projection: co=256, si=cs_cam_turn, d=420-z, y_tilt=-z*90 */
  rx = (x * 256 + z * cs_cam_turn) / 256;
  rz = (z * 256 - x * cs_cam_turn) / 256;
  d = 420 - rz;
  if (d < 80) d = 80;
  tmp.p[i].x = cs_cam_cx + rx * cs_cam_scale / d;
  tmp.p[i].y = cs_cam_cy + (y * cs_cam_scale - rz * 90) / d;
  tmp.depth += rz;
 }
 /* 2D screen-space backface culling (CW front-facing has cross > 0 in Y-down screen coords) */
 cross = (tmp.p[1].x - tmp.p[0].x) * (tmp.p[2].y - tmp.p[0].y)
       - (tmp.p[1].y - tmp.p[0].y) * (tmp.p[2].x - tmp.p[0].x);
 if (cross <= 0) return;
 /* Trivial clip-box reject */
 minx = tmp.p[0].x; maxx = minx;
 if (tmp.p[1].x < minx) minx = tmp.p[1].x; else if (tmp.p[1].x > maxx) maxx = tmp.p[1].x;
 if (tmp.p[2].x < minx) minx = tmp.p[2].x; else if (tmp.p[2].x > maxx) maxx = tmp.p[2].x;
 if (maxx < cs_clip_x0 || minx > cs_clip_x1) return;
 miny = tmp.p[0].y; maxy = miny;
 if (tmp.p[1].y < miny) miny = tmp.p[1].y; else if (tmp.p[1].y > maxy) maxy = tmp.p[1].y;
 if (tmp.p[2].y < miny) miny = tmp.p[2].y; else if (tmp.p[2].y > maxy) maxy = tmp.p[2].y;
 if (maxy < cs_clip_y0 || miny > cs_clip_y1) return;
 cs_tris[cs_nt++] = tmp;
}

static void cs_quad(V3 a, V3 b, V3 c, V3 d, int color) {
 cs_tri(a, b, c, color);
 cs_tri(a, c, d, color);
}

/* EXACT Page 1 solid() geometry with consistent outward CW winding for backface culling */
static void cs_kk_solid(int x, int y, int z, int rx, int ry, int rz, int color) {
 if (rx < 11 && ry <= rx * 2) {
  V3 v[6];
  static const int faces[8][3] = {
   {0,4,2},{0,3,4},{0,5,3},{0,2,5},
   {1,2,4},{1,4,3},{1,3,5},{1,5,2}
  };
  int q;
  v[0] = vert(x, y - ry, z); v[1] = vert(x, y + ry, z);
  v[2] = vert(x - rx, y, z); v[3] = vert(x + rx, y, z);
  v[4] = vert(x, y, z + rz); v[5] = vert(x, y, z - rz);
  for (q = 0; q < 8; q++) cs_tri(v[faces[q][0]], v[faces[q][1]], v[faces[q][2]], color == 0 ? (q & 1) : color);
  return;
 }
 {
  static const int cs6[6] = {256,128,-128,-256,-128,128}, sn6[6] = {0,222,222,0,-222,-222};
  V3 upper[6], lower[6], top = vert(x, y - ry, z), bottom = vert(x, y + ry, z);
  int i, j;
  for (i = 0; i < 6; i++) {
   upper[i] = vert(x + rx * cs6[i] * 4 / 1280, y - ry / 2, z + rz * sn6[i] * 4 / 1280);
   if (rx >= 25 && color == 0) upper[i].y = y - ry;
   lower[i] = vert(upper[i].x, y + ry / 2, upper[i].z);
  }
  for (i = 0; i < 6; i++) {
   int tone = color;
   if (color == 0) tone = (i == 0 || i == 5) ? 0 : (i == 1 || i == 4) ? 1 : 2;
   j = (i + 1) % 6;
   cs_tri(top, upper[i], upper[j], tone);
   cs_tri(upper[i], lower[i], lower[j], tone);
   cs_tri(upper[i], lower[j], upper[j], tone);
   cs_tri(lower[i], bottom, lower[j], tone);
  }
 }
}

/* Lean 6-sided sculpted 3D ellipsoid (24 tris submitted, ~12 after backface culling) */
static void cs_sculpt_ellipsoid(int x, int y, int z, int rx, int ry, int rz, int c_hi, int c_mid, int c_sh, int c_dk) {
 static const int c6[6] = {256,128,-128,-256,-128,128};
 static const int s6[6] = {0,222,222,0,-222,-222};
 V3 r1[6], r2[6], top = vert(x, y - ry, z), bot = vert(x, y + ry, z);
 int i, j;
 for (i = 0; i < 6; i++) {
  r1[i] = vert(x + rx * c6[i] * 22 / (256 * 25), y - ry * 46 / 100, z + rz * s6[i] * 22 / (256 * 25));
  r2[i] = vert(x + rx * c6[i] * 22 / (256 * 25), y + ry * 46 / 100, z + rz * s6[i] * 22 / (256 * 25));
 }
 for (i = 0; i < 6; i++) {
  int t_top = (i == 1 || i == 2) ? c_hi : (i == 0 || i == 5) ? c_mid : c_sh;
  int t_mid = (i == 1 || i == 2) ? c_mid : (i == 0 || i == 5) ? c_sh : c_dk;
  int t_bot = (i == 1 || i == 2) ? c_sh : c_dk;
  j = (i + 1) % 6;
  cs_tri(top, r1[i], r1[j], t_top);
  cs_tri(r1[i], r2[i], r2[j], t_mid);
  cs_tri(r1[i], r2[j], r1[j], t_mid);
  cs_tri(r2[i], bot, r2[j], t_bot);
 }
}

/* Lean 6-sided 3D tube segment (12 tris submitted, ~6 after backface culling) */
static void cs_tube(V3 a, V3 b, int r, int c_hi, int c_mid, int c_sh) {
 static const int c6[6] = {256,128,-128,-256,-128,128};
 static const int s6[6] = {0,222,222,0,-222,-222};
 V3 p[6], q[6];
 int i, dx = b.x - a.x, dy = b.y - a.y, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
 int len = ax > ay ? ax + ay / 2 : ay + ax / 2, nx, ny;
 if (!len) len = 1;
 nx = -dy * r / len; ny = dx * r / len;
 for (i = 0; i < 6; i++) {
  int ux = nx * c6[i] / 256, uy = ny * c6[i] / 256, uz = r * s6[i] / 256;
  p[i] = vert(a.x + ux, a.y + uy, a.z + uz);
  q[i] = vert(b.x + ux, b.y + uy, b.z + uz);
 }
 for (i = 0; i < 6; i++) {
  int j = (i + 1) % 6;
  int col = (i == 0 || i == 1) ? c_hi : (i == 2 || i == 5) ? c_mid : c_sh;
  cs_quad(p[i], p[j], q[j], q[i], col);
 }
}

/* Exact Page 1 kk_forearm() for K.K.'s arms */
static void cs_kk_arm(V3 a, V3 b, int radius) {
 V3 p[4], q[4];
 int i, dx = b.x - a.x, dy = b.y - a.y, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
 int len = ax > ay ? ax + ay / 2 : ay + ax / 2, nx, ny;
 if (!len) len = 1;
 nx = -dy * radius / len; ny = dx * radius / len;
 p[0] = vert(a.x + nx, a.y + ny, a.z); p[1] = vert(a.x, a.y, a.z + radius);
 p[2] = vert(a.x - nx, a.y - ny, a.z); p[3] = vert(a.x, a.y, a.z - radius);
 q[0] = vert(b.x + nx, b.y + ny, b.z); q[1] = vert(b.x, b.y, b.z + radius);
 q[2] = vert(b.x - nx, b.y - ny, b.z); q[3] = vert(b.x, b.y, b.z - radius);
 for (i = 0; i < 4; i++) cs_quad(p[i], p[(i + 1) & 3], q[(i + 1) & 3], q[i], i & 1);
 cs_tri(p[0], p[2], p[1], 0); cs_tri(p[0], p[3], p[2], 1);
 cs_tri(q[0], q[1], q[2], 0); cs_tri(q[0], q[2], q[3], 1);
}

/* Clean 3D box (outward CW faces; backface culling skips hidden sides automatically) */
static void cs_box(int x0, int y0, int z0, int x1, int y1, int z1, int ctop, int cfront, int cside) {
 V3 a = vert(x0, y0, z1), b = vert(x1, y0, z1), c = vert(x1, y1, z1), d = vert(x0, y1, z1);
 V3 e = vert(x0, y0, z0), f = vert(x1, y0, z0), g = vert(x1, y1, z0), h = vert(x0, y1, z0);
 cs_quad(e, f, b, a, ctop);
 cs_quad(a, b, c, d, cfront);
 cs_quad(b, f, g, c, cside);
 cs_quad(e, a, d, h, cside);
}

/* 32-bit aligned horizontal span fill with optional rounded-corner clip */
static void cs_soft_span(int y, int xl, int xr, unsigned short c16, U32 c32) {
 int x;
 if (xl > xr) { x = xl; xl = xr; xr = x; }
 if (cs_rc_on) {
  int d0 = y - cs_rc_y0, d1 = cs_rc_y1 - y;
  int dm = d0 < d1 ? d0 : d1;
  if (dm >= 0 && dm < 8) {
   int ins = cs_rc_ins[dm];
   if (xl < cs_rc_x0 + ins) xl = cs_rc_x0 + ins;
   if (xr > cs_rc_x1 - ins) xr = cs_rc_x1 - ins;
  }
 }
 if (xl < cs_clip_x0) xl = cs_clip_x0;
 if (xr > cs_clip_x1) xr = cs_clip_x1;
 if (xl > xr) return;
 if (cs_dib_deep) {
  U32 *row = ((U32 *)cs_dib_px) + y * CS_STAGE_W;
  for (x = xl; x <= xr; x++) row[x] = c32;
 } else {
  unsigned short *row = ((unsigned short *)cs_dib_px) + y * CS_STAGE_W + xl;
  int n = xr - xl + 1;
  if (n > 0 && (xl & 1)) { *row++ = c16; n--; }
  if (n >= 2) {
   U32 pair = (U32)c16 | ((U32)c16 << 16);
   U32 *p32 = (U32 *)row;
   int pairs = n >> 1;
   while (pairs--) *p32++ = pair;
   row = (unsigned short *)p32;
   n &= 1;
  }
  if (n) *row = c16;
 }
}

/* Fast 32-bit Q16 fixed-point scanline triangle rasterizer (ZERO 64-bit divisions!) */
static void cs_soft_tri(const POINT *p, int color) {
 POINT a = p[0], b = p[1], d = p[2], t;
 unsigned short c16 = cs_pal565[color];
 U32 c32 = cs_pal888[color];
 int dy_ad, step_ad, x_ad0;
 if (a.y > b.y) { t = a; a = b; b = t; }
 if (b.y > d.y) { t = b; b = d; d = t; }
 if (a.y > b.y) { t = a; a = b; b = t; }
 dy_ad = d.y - a.y;
 if (dy_ad <= 0 || d.y < cs_clip_y0 || a.y > cs_clip_y1) return;
 if (a.x < -4000 || a.x > 4000 || b.x < -4000 || b.x > 4000 || d.x < -4000 || d.x > 4000) return;
 step_ad = ((d.x - a.x) * 65536) / dy_ad;
 x_ad0 = (a.x + 4096) * 65536 + 32768;
 if (b.y > a.y && b.y >= cs_clip_y0 && a.y <= cs_clip_y1) {
  int dy_ab = b.y - a.y;
  int step_ab = ((b.x - a.x) * 65536) / dy_ab;
  int y_end = (d.y == b.y) ? b.y : (b.y - 1);
  int y0 = a.y < cs_clip_y0 ? cs_clip_y0 : a.y;
  int y1 = y_end > cs_clip_y1 ? cs_clip_y1 : y_end;
  int y;
  int x0 = x_ad0 + step_ad * (y0 - a.y);
  int x1 = (a.x + 4096) * 65536 + 32768 + step_ab * (y0 - a.y);
  for (y = y0; y <= y1; y++) {
   cs_soft_span(y, (int)((U32)x0 >> 16) - 4096, (int)((U32)x1 >> 16) - 4096, c16, c32);
   x0 += step_ad;
   x1 += step_ab;
  }
 }
 if (d.y > b.y && d.y >= cs_clip_y0 && b.y <= cs_clip_y1) {
  int dy_bd = d.y - b.y;
  int step_bd = ((d.x - b.x) * 65536) / dy_bd;
  int y0 = b.y < cs_clip_y0 ? cs_clip_y0 : b.y;
  int y1 = d.y > cs_clip_y1 ? cs_clip_y1 : d.y;
  int y;
  int x0 = x_ad0 + step_ad * (y0 - a.y);
  int x1 = (b.x + 4096) * 65536 + 32768 + step_bd * (y0 - b.y);
  for (y = y0; y <= y1; y++) {
   cs_soft_span(y, (int)((U32)x0 >> 16) - 4096, (int)((U32)x1 >> 16) - 4096, c16, c32);
   x0 += step_ad;
   x1 += step_bd;
  }
 }
}

/* Shell sort (fast O(N^1.2) depth sort, zero recursion) */
static void cs_sort_tris(void) {
 static const int gaps[5] = {121, 40, 13, 4, 1};
 int g, i, j;
 for (g = 0; g < 5; g++) {
  int gap = gaps[g];
  if (gap >= cs_nt) continue;
  for (i = gap; i < cs_nt; i++) {
   CS_TRI t = cs_tris[i];
   for (j = i; j >= gap && cs_tris[j - gap].depth > t.depth; j -= gap) {
    cs_tris[j] = cs_tris[j - gap];
   }
   cs_tris[j] = t;
  }
 }
}

static void cs_flush_3d(H dc, int use_dib) {
 int i;
 if (cs_nt <= 0) return;
 cs_sort_tris();
 if (use_dib && cs_dib_px) {
  for (i = 0; i < cs_nt; i++) cs_soft_tri(cs_tris[i].p, cs_tris[i].color);
  return;
 }
 /* Non-DIB GDI fallback: uses cs_poly (cached GDI + safe temp fallback, never drops) */
 for (i = 0; i < cs_nt; i++) {
  int c = cs_tris[i].color;
  U32 col = rgb(cs_pal[c][0], cs_pal[c][1], cs_pal[c][2]);
  if (cs_rc_on) {
   POINT cp[3];
   int k;
   for (k = 0; k < 3; k++) {
    cp[k].x = cs_clamp(cs_tris[i].p[k].x, cs_clip_x0, cs_clip_x1);
    cp[k].y = cs_clamp(cs_tris[i].p[k].y, cs_clip_y0, cs_clip_y1);
   }
   cs_poly(dc, cp, 3, col);
  } else {
   cs_poly(dc, cs_tris[i].p, 3, col);
  }
 }
}

/* ---- Lean Sculpted Old-School 3D Red Rotary Desk Phone ---- */
/* Continuous swept 7-station x 6-sided curved retro red handset (~68 culled tris) */
static void cs_build_handset(void) {
 static const int c6[6] = {256,128,-128,-256,-128,128};
 static const int s6[6] = {0,222,222,0,-222,-222};
 static const int sx[7]  = {-25,-21,-13,  0, 13, 21, 25};
 static const int sy[7]  = {  5, -4,-10,-12,-10, -4,  5};
 static const int nx[7]  = {-240,-172,-88,  0, 88,172,240};
 static const int ny[7]  = { -88,-190,-240,-256,-240,-190,-88};
 static const int rad[7] = {  9,  6,  5,  5,  5,  6,  9};
 V3 ring[7][6];
 int s, i, j;
 for (s = 0; s < 7; s++) {
  int r = rad[s];
  for (i = 0; i < 6; i++) {
   int vx = sx[s] + (nx[s] * r * c6[i]) / (256 * 256);
   int vy = sy[s] + (ny[s] * r * c6[i]) / (256 * 256);
   int vz = (r * s6[i]) / 256;
   ring[s][i] = vert(vx, vy, vz);
  }
 }
 for (s = 0; s < 6; s++) {
  for (i = 0; i < 6; i++) {
   int col = (i == 0 || i == 1) ? 6 : (i == 2 || i == 5) ? 7 : (i == 3) ? 8 : 9;
   j = (i + 1) % 6;
   /* Outward CW winding */
   cs_quad(ring[s][i], ring[s + 1][i], ring[s + 1][j], ring[s][j], col);
  }
 }
 /* Rounded ear/mouthpiece bell caps + compact dark receiver speaker caps */
 cs_sculpt_ellipsoid(-25, 4, 0, 9, 6, 9, 6, 7, 8, 9);
 cs_sculpt_ellipsoid( 25, 4, 0, 9, 6, 9, 6, 7, 8, 9);
 cs_kk_solid(-25, 9, 1, 6, 2, 6, 5);
 cs_kk_solid( 25, 9, 1, 6, 2, 6, 5);
}

/* Lean 10-sided, 4-ring sculpted Bell-500 retro red telephone base (~95 culled tris) */
static void cs_build_phone_base(void) {
 static const int c10[10] = {256,207,79,-79,-207,-256,-207,-79,79,207};
 static const int s10[10] = {0,150,243,243,150,0,-150,-243,-243,-150};
 V3 r0[10], r1[10], r2[10], r3[10], cap = vert(0, -11, -3);
 int i, j;
 for (i = 0; i < 10; i++) {
  int cx = c10[i], sz = s10[i];
  int slope = sz > 0 ? sz * 4 / 256 : 0;
  r0[i] = vert(29 * cx / 256, 14, 24 * sz / 256);
  r1[i] = vert(29 * cx / 256,  9, 24 * sz / 256);
  r2[i] = vert(24 * cx / 256, -2 + slope, 18 * sz / 256 - 1);
  r3[i] = vert(16 * cx / 256, -10, 10 * sz / 256 - 3);
 }
 for (i = 0; i < 10; i++) {
  int c_low = (i >= 1 && i <= 3) ? 7 : (i == 0 || i == 4 || i == 9) ? 8 : 9;
  int c_mid = (i >= 1 && i <= 3) ? 6 : (i == 0 || i == 4 || i == 9) ? 7 : 8;
  j = (i + 1) % 10;
  /* Outward CW winding */
  cs_quad(r1[i], r0[i], r0[j], r1[j], 5);     /* dark rubber foot base */
  cs_quad(r2[i], r1[i], r1[j], r2[j], c_low); /* rounded lower skirt */
  cs_quad(r3[i], r2[i], r2[j], r3[j], c_mid); /* smooth sloped waist & shoulder */
  cs_tri(cap, r3[i], r3[j], 6);               /* smooth domed crown */
 }
 /* Sleek chrome cradle forks */
 cs_box(-16, -17, -5, -12, -9, -1, 12, 12, 23);
 cs_box( 12, -17, -5,  16, -9, -1, 12, 12, 23);
 cs_kk_solid(-14, -17, -3, 4, 2, 5, 12);
 cs_kk_solid( 14, -17, -3, 4, 2, 5, 12);

 /* 10-sided classic Rotary Dial seated cleanly on the sloped front */
 {
  V3 cen_o = vert(0, 4, 23), cen_d = vert(0, 4, 25), cen_h = vert(0, 4, 27);
  for (i = 0; i < 10; i++) {
   int j2 = (i + 1) % 10;
   V3 o1 = vert(13 * c10[i] / 256, 4 + 10 * s10[i] / 256, 23 - s10[i] * 2 / 256);
   V3 o2 = vert(13 * c10[j2] / 256, 4 + 10 * s10[j2] / 256, 23 - s10[j2] * 2 / 256);
   V3 d1 = vert(11 * c10[i] / 256, 4 + 8 * s10[i] / 256, 25 - s10[i] * 2 / 256);
   V3 d2 = vert(11 * c10[j2] / 256, 4 + 8 * s10[j2] / 256, 25 - s10[j2] * 2 / 256);
   V3 h1 = vert(5 * c10[i] / 256, 4 + 4 * s10[i] / 256, 27 - s10[i] / 256);
   V3 h2 = vert(5 * c10[j2] / 256, 4 + 4 * s10[j2] / 256, 27 - s10[j2] / 256);
   cs_tri(cen_o, o1, o2, (i < 5) ? 12 : 23);
   cs_tri(cen_d, d1, d2, (i < 5) ? 10 : 11);
   cs_tri(cen_h, h1, h2, 20);
  }
  /* 6 crisp evenly spaced finger holes around the rotary wheel */
  for (i = 0; i < 6; i++) {
   int a = (120 + i * 136) & 1023;
   int fx = 8 * cs_cos256(a) / 256, fy = 4 + 6 * cs_sin256(a) / 256;
   int fz = 28 - cs_sin256(a) * 2 / 256;
   cs_quad(vert(fx - 1, fy - 1, fz), vert(fx + 1, fy - 1, fz),
           vert(fx + 1, fy + 1, fz), vert(fx - 1, fy + 1, fz), 4);
  }
  /* Silver finger stop on lower-right */
  cs_quad(vert(8, 7, 28), vert(14, 9, 27), vert(13, 11, 27), vert(7, 9, 28), 12);
 }
}

/* ---- Exact Page 1 K.K. Slider Head (reusable in both desk scene & close-up portrait) ---- */
static void cs_build_kk_head(int kx, int ky, int kz, int yaw, int pitch, int roll, int eye_mode, int mouth_open) {
 cs_head_begin(kx, ky - 14, kz + 3, yaw, pitch, roll);
 /* Exact Page 1 kk_mesh head, ears, brows, muzzle, nose */
 cs_kk_solid(kx, ky - 36, kz + 3, 27, 25, 23, 0);
 cs_kk_solid(kx - 25, ky - 34, kz + 7, 7, 17, 7, 0);
 cs_kk_solid(kx + 25, ky - 34, kz + 7, 7, 17, 7, 0);
 /* Eyebrows (consistent CW winding for both left & right) */
 {
  int bl = eye_mode == 1 ? -4 : eye_mode == 3 ? 2 : 0;
  int bt = eye_mode == 3 ? 3 : 0;
  cs_quad(vert(kx - 18, ky - 44 + bl, kz + 24), vert(kx - 6, ky - 40 + bl + bt, kz + 26),
          vert(kx - 4, ky - 36 + bl + bt, kz + 26), vert(kx - 18, ky - 38 + bl, kz + 24), 4);
  cs_quad(vert(kx + 6, ky - 40 + bl + bt, kz + 26), vert(kx + 18, ky - 44 + bl, kz + 24),
          vert(kx + 18, ky - 38 + bl, kz + 24), vert(kx + 4, ky - 36 + bl + bt, kz + 26), 4);
 }
 /* Eyes: 0=closed sleepy, 1=wide surprised, 2=exact Page 1 eyes, 3=deadpan grumpy */
 if (eye_mode == 0) {
  cs_quad(vert(kx - 15, ky - 34, kz + 25), vert(kx - 6, ky - 33, kz + 26),
          vert(kx - 6, ky - 31, kz + 26), vert(kx - 15, ky - 32, kz + 25), 5);
  cs_quad(vert(kx + 6, ky - 33, kz + 26), vert(kx + 15, ky - 34, kz + 25),
          vert(kx + 15, ky - 32, kz + 25), vert(kx + 6, ky - 31, kz + 26), 5);
 } else if (eye_mode == 1) {
  cs_kk_solid(kx - 10, ky - 33, kz + 23, 6, 7, 2, 20);
  cs_kk_solid(kx + 10, ky - 33, kz + 23, 6, 7, 2, 20);
  cs_kk_solid(kx - 10, ky - 33, kz + 26, 3, 4, 1, 5);
  cs_kk_solid(kx + 10, ky - 33, kz + 26, 3, 4, 1, 5);
 } else if (eye_mode == 3) {
  cs_kk_solid(kx - 10, ky - 32, kz + 24, 4, 4, 2, 5);
  cs_kk_solid(kx + 10, ky - 32, kz + 24, 4, 4, 2, 5);
  cs_quad(vert(kx - 15, ky - 37, kz + 26), vert(kx - 5, ky - 34, kz + 27),
          vert(kx - 5, ky - 32, kz + 27), vert(kx - 15, ky - 34, kz + 26), 0);
  cs_quad(vert(kx + 5, ky - 34, kz + 27), vert(kx + 15, ky - 37, kz + 26),
          vert(kx + 15, ky - 34, kz + 26), vert(kx + 5, ky - 32, kz + 27), 0);
 } else {
  cs_kk_solid(kx - 10, ky - 33, kz + 24, 4, 5, 2, 5);
  cs_kk_solid(kx + 10, ky - 33, kz + 24, 4, 5, 2, 5);
 }
 /* Exact Page 1 muzzle, button nose, vertical philtrum line, and talking mouth */
 cs_kk_solid(kx, ky - 23, kz + 26, 13, 8, 6, 0);
 cs_kk_solid(kx, ky - 25, kz + 32, 5, 4, 3, 5);
 cs_quad(vert(kx, ky - 22, kz + 33), vert(kx + 1, ky - 22, kz + 33),
         vert(kx + 1, ky - 16, kz + 31), vert(kx, ky - 16, kz + 31), 4);
 if (mouth_open > 0) {
  int ry = 2 + mouth_open / 3;
  cs_kk_solid(kx, ky - 14 + ry / 2, kz + 34, 6 + mouth_open / 4, ry, 2, 5);
  if (ry > 3) cs_kk_solid(kx, ky - 13 + ry, kz + 35, 4, ry / 3 + 1, 1, 19);
 }
 cs_h_on = 0;
}

/* ---- Scene Pose & Split Static / Dynamic 3D Assemblies ---- */
typedef struct {
 int kk_x, kk_y, kk_z;
 int head_yaw, head_pitch, head_roll;
 int eye_mode;
 int mouth_open;
 int breathe;
 V3 r_hand;
 int phone_hop, phone_roll;
 int hs_held, hs_hop, hs_roll;
 int hs_x, hs_y, hs_z, hs_yaw, hs_pitch;
} CS_POSE;

static void cs_set_stage_cam(void) {
 cs_cam_cx = 400; cs_cam_cy = 186; cs_cam_scale = 620; cs_cam_turn = 34;
 cs_clip_x0 = 0; cs_clip_y0 = 0; cs_clip_x1 = CS_STAGE_W - 1; cs_clip_y1 = CS_STAGE_H - 1;
 cs_rc_on = 0;
 cs_h_on = 0; cs_o_on = 0;
}

/* Static 3D furniture + K.K. lower body (rendered ONCE into cs_static_bg!) */
static void cs_build_static_3d(void) {
 int kx = -48, ky = 4, kz = 0;
 /* 1. 3D G-Market Sky-Navy Swivel Office Chair */
 cs_tube(vert(kx, ky + 32, kz - 12), vert(kx, ky + 56, kz - 12), 4, 12, 23, 15);
 cs_tube(vert(kx, ky + 53, kz - 12), vert(kx - 24, ky + 62, kz + 0), 3, 14, 15, 5);
 cs_tube(vert(kx, ky + 53, kz - 12), vert(kx + 24, ky + 62, kz + 0), 3, 14, 15, 5);
 cs_tube(vert(kx, ky + 53, kz - 12), vert(kx - 18, ky + 59, kz - 26), 3, 14, 15, 5);
 cs_tube(vert(kx, ky + 53, kz - 12), vert(kx + 18, ky + 59, kz - 26), 3, 14, 15, 5);
 cs_box(kx - 23, ky + 25, kz - 26, kx + 23, ky + 33, kz + 6, 13, 14, 15);
 cs_box(kx - 21, ky - 24, kz - 28, kx + 21, ky + 24, kz - 20, 13, 14, 15);
 cs_sculpt_ellipsoid(kx, ky - 24, kz - 24, 21, 7, 5, 13, 13, 14, 15);
 cs_box(kx - 27, ky + 6, kz - 20, kx - 21, ky + 11, kz + 6, 13, 14, 15);

 /* 2. K.K. Slider static seated legs, feet, lower hips & left arm on armrest */
 cs_kk_solid(kx - 9, ky + 28, kz + 5, 6, 17, 7, 0);
 cs_kk_solid(kx + 9, ky + 28, kz + 5, 6, 17, 7, 0);
 cs_kk_solid(kx - 9, ky + 43, kz + 13, 12, 6, 15, 0);
 cs_kk_solid(kx + 9, ky + 43, kz + 13, 12, 6, 15, 0);
 cs_kk_solid(kx, ky + 12, kz, 17, 16, 13, 0);
 cs_kk_solid(kx - 20, ky, kz + 6, 6, 12, 6, 0);
 cs_kk_arm(vert(kx - 20, ky + 6, kz + 8), vert(kx - 24, ky + 8, kz + 18), 4);
 cs_kk_solid(kx - 24, ky + 8, kz + 20, 5, 4, 4, 0);

 /* 3. Warm-Wood Desk (cleanly in front of K.K.'s legs & lower hips) */
 cs_box(-132, 34, 16, 146, 43, 64, 16, 17, 18);
 cs_box(-126, 43, 52, -112, 86, 62, 17, 17, 18);
 cs_box( 126, 43, 52,  140, 86, 62, 17, 17, 18);
 cs_box(-112, 43, 54,  126, 76, 60, 17, 18, 18);
}

/* Dynamic per-frame 3D objects ONLY (K.K. upper torso/head/right-arm, handset, cord, + phone base only if hopping!) */
static void cs_build_dynamic_3d(const CS_POSE *p, int include_phone_base) {
 int kx = p->kk_x, ky = p->kk_y, kz = p->kk_z;
 int px = 50, py = 20, pz = 34;
 V3 r_sh, r_el, r_wr;

 /* K.K. upper breathing torso (strictly above desk front edge!) + head */
 cs_kk_solid(kx, ky - 2 + p->breathe / 2, kz, 18, 21, 14, 0);
 cs_build_kk_head(kx, ky + p->breathe, kz, p->head_yaw, p->head_pitch, p->head_roll, p->eye_mode, p->mouth_open);

 /* K.K.'s articulated right arm */
 r_sh = vert(kx + 20, ky - 2, kz + 6);
 r_wr = p->r_hand;
 r_el = vert((r_sh.x + r_wr.x) / 2 + 10, (r_sh.y + r_wr.y) / 2 + 10, (r_sh.z + r_wr.z) / 2 + 6);
 cs_kk_solid(r_sh.x, r_sh.y, r_sh.z, 6, 10, 6, 0);
 cs_kk_arm(r_sh, r_el, 4);
 cs_kk_arm(r_el, r_wr, 4);
 cs_kk_solid(r_wr.x, r_wr.y, r_wr.z, 5, 4, 4, 0);

 /* Phone base (only emitted when hopping/tilting or when cs_phone_still cache is unavailable) */
 if (include_phone_base) {
  cs_obj_begin(px, py - p->phone_hop, pz, -24, 0, p->phone_roll);
  cs_build_phone_base();
  cs_o_on = 0;
 }

 /* Coiled red telephone cord connecting base to handset */
 {
  V3 c0 = vert(px - 24, py + 7 - p->phone_hop, pz + 4);
  V3 c2 = p->hs_held ? vert(p->hs_x - 3, p->hs_y + 18, p->hs_z + 2)
                     : vert(px - 25, py - 14 - p->phone_hop - p->hs_hop, pz + 1);
  V3 c1 = vert((c0.x + c2.x) / 2 - 8, (c0.y + c2.y) / 2 + 15, (c0.z + c2.z) / 2 + 6);
  cs_tube(c0, c1, 2, 8, 9, 22);
  cs_tube(c1, c2, 2, 8, 9, 22);
 }

 /* 3D Red Handset (either rattling on cradle OR held by K.K.) */
 if (p->hs_held) {
  cs_obj_begin(p->hs_x, p->hs_y, p->hs_z, p->hs_yaw, p->hs_pitch, p->hs_roll);
 } else {
  cs_obj_begin(px, py - 14 - p->phone_hop - p->hs_hop, pz, -24, 0, p->hs_roll);
 }
 cs_build_handset();
 cs_o_on = 0;
}

/* ---- Native G Market Page 1 Sky Background (explicit yoff for offscreen vs fallback DC) ---- */
static void cs_draw_sky_bg(H dc, int yoff) {
 int y;
 for (y = 0; y < CS_STAGE_H; y += 8) {
  int gy = y + CS_BAR_H;
  U32 sky = gy < 240 ? rgb(160, 212, 234)
                     : rgb(160 + (gy - 240) * 62 / 240, 212 + (gy - 240) * 19 / 240, 234 + (gy - 240) * 4 / 240);
  shape(dc, 0, 0, y + yoff, CS_STAGE_W, 8, 0, sky, sky, 1);
 }
 /* Soft pastel clouds matching Page 1 home_clouds */
 cloud(dc, 42, 220 + yoff, 44, rgb(239, 248, 246));
 cloud(dc, 616, 210 + yoff, 46, rgb(239, 248, 246));
 cloud(dc, 240, 28 + yoff, 28, rgb(228, 246, 250));
 /* Subtle Page 1 ground ellipse shadow under chair & desk */
 shape(dc, 2, 165, 294 + yoff, 470, 26, 0, rgb(159, 191, 193), rgb(159, 191, 193), 1);
}

/* ---- Outlined Comic Text matching Page 1 glyph_init() palette ---- */
static void cs_draw_gmarket_text(H dc, const W *txt, int x, int y, int w, int h, int sz, U32 fill, U32 edge, U32 shad) {
 static const int dx[4] = {-2, 2, 0, 0}, dy[4] = {0, 0, -2, 2};
 int i;
 label(dc, txt, x + 3, y + 4, w, h, sz, shad, 1);
 for (i = 0; i < 4; i++) label(dc, txt, x + dx[i], y + dy[i], w, h, sz, edge, 1);
 label(dc, txt, x, y, w, h, sz, fill, 1);
}

/* Quantized to 3 fixed font sizes (18, 24, 30) so font_cached_face() (40 slots) is never exhausted */
static void cs_draw_snooze_zs(H dc, U32 now) {
 int i;
 for (i = 0; i < 4; i++) {
  U32 cyc = (now + (U32)i * 650u) % 2600u;
  int prog = (int)(cyc * 256u / 2600u);
  int zx = 326 + i * 6 + prog * 34 / 256 + cs_sin256(prog * 3 + i * 240) * 14 / 256;
  int zy = 148 - prog * 96 / 256;
  int sz = (prog < 64 || prog >= 220) ? 18 : (prog < 140 || prog >= 196) ? 24 : 30;
  const W *ch = (i & 1) ? L("z") : L("Z");
  cs_draw_gmarket_text(dc, ch, zx - 20, zy - 20, 44, 44, sz, rgb(255, 254, 239), rgb(23, 111, 183), rgb(99, 164, 192));
 }
}

static void cs_draw_alert_bang(H dc, int cx, int cy, int prog256) {
 int pop = cs_ease_back(prog256 < 128 ? prog256 * 2 : 256);
 int r = 24 * pop / 256;
 if (r < 6) r = 6;
 shape(dc, 2, cx - r - 5, cy - r - 2, (r + 5) * 2, (r + 5) * 2, 0, rgb(110, 160, 197), rgb(110, 160, 197), 1);
 shape(dc, 2, cx - r - 6, cy - r - 6, (r + 6) * 2, (r + 6) * 2, 0, rgb(255, 253, 230), rgb(72, 117, 171), 3);
 cs_sparkle(dc, cx - r - 14, cy - r + 4, 8, rgb(235, 253, 255));
 cs_sparkle(dc, cx + r + 14, cy - r + 2, 7, rgb(255, 255, 250));
 cs_draw_gmarket_text(dc, L("!"), cx - 18, cy - 22, 36, 44, 34, rgb(232, 62, 68), rgb(29, 61, 99), rgb(159, 191, 193));
}

static void cs_draw_ring_waves(H dc, int cx, int cy, U32 now) {
 int pulse = (int)((now / 70u) & 3u);
 int side, k;
 for (side = -1; side <= 1; side += 2) {
  for (k = 0; k < 2; k++) {
   int dist = 54 + k * 20 + (pulse & 1) * 5;
   int bx = cx + side * dist;
   int by = cy - 12;
   int h = 18 + k * 10;
   int bow = side * (8 + k * 4);
   POINT arc[6] = {
    {bx - side * 2, by - h},
    {bx + bow, by - h / 3},
    {bx + bow, by + h / 3},
    {bx - side * 2, by + h},
    {bx + bow - side * 6, by + h / 3},
    {bx + bow - side * 6, by - h / 3}
   };
   POINT out_arc[6] = {
    {arc[0].x - side * 2, arc[0].y - 2}, {arc[1].x + side * 2, arc[1].y}, {arc[2].x + side * 2, arc[2].y},
    {arc[3].x - side * 2, arc[3].y + 2}, {arc[4].x - side * 2, arc[4].y}, {arc[5].x - side * 2, arc[5].y}
   };
   cs_poly(dc, out_arc, 6, rgb(72, 117, 171));
   cs_poly(dc, arc, 6, k == 0 ? rgb(255, 253, 230) : rgb(193, 246, 246));
  }
 }
 if (pulse == 0 || pulse == 2) {
  cs_draw_gmarket_text(dc, L("RING!"), cx - 58, cy - 84 - (pulse == 2 ? 5 : 0), 116, 32, 20,
   rgb(255, 254, 239), rgb(23, 111, 183), rgb(99, 164, 192));
 }
}

static void cs_draw_clack_star(H dc, int cx, int cy, int prog256) {
 int r = 14 + prog256 * 20 / 256;
 cs_sparkle(dc, cx, cy, r, rgb(255, 254, 239));
 cs_sparkle(dc, cx - 22, cy - 10, 8, rgb(227, 255, 251));
 cs_sparkle(dc, cx + 22, cy - 12, 8, rgb(227, 255, 251));
 cs_draw_gmarket_text(dc, L("CLACK!"), cx - 58, cy - 42, 116, 30, 20,
  rgb(255, 254, 239), rgb(23, 111, 183), rgb(99, 164, 192));
}

/* ---- Native G Market Glossy Puffy Buttons (100% cached GDI!) ---- */
static void cs_puffy_pill(H dc, int x, int y, int w, int h, int style, const W *caption) {
 /* style: 0=Accept (fresh G Market mint-aqua), 1=Decline/Hangup (soft glossy coral) */
 int radius = h * 2 / 3;
 U32 shadow = rgb(110, 160, 197);
 U32 edge   = style == 1 ? rgb(172, 86, 98) : rgb(56, 140, 124);
 U32 body   = style == 1 ? rgb(250, 188, 192) : rgb(176, 246, 220);
 U32 shine  = style == 1 ? rgb(255, 226, 228) : rgb(224, 255, 244);
 U32 txtcol = style == 1 ? rgb(112, 30, 42) : rgb(29, 61, 99);
 int icx = x + 35, icy = y + (h - 3) / 2, ir = 9;
 if (style == 0) shape(dc, 1, x - 4, y - 4, w + 8, h + 6, radius + 6, rgb(214, 255, 246), rgb(214, 255, 246), 1);
 shape(dc, 1, x + 1, y + 4, w - 2, h - 3, radius, shadow, shadow, 1);
 shape(dc, 1, x, y, w, h - 3, radius, body, edge, 2);
 shape(dc, 1, x + 6, y + 4, w - 12, h / 2 - 4, radius - 4, shine, shine, 1);
 if (style == 0) {
  cs_line(dc, icx - ir, icy, 2 * ir / 3, ir, 2, edge);
  cs_line(dc, icx - ir / 3, icy + ir, 4 * ir / 3, -2 * ir, 2, edge);
 } else {
  cs_line(dc, icx - ir, icy - ir, 2 * ir, 2 * ir, 2, txtcol);
  cs_line(dc, icx - ir, icy + ir, 2 * ir, -2 * ir, 2, txtcol);
 }
 label(dc, caption, x + 44, y - 1, w - 58, h - 3, 20, txtcol, 1);
}

/* ---- Native G Market Dual Portraits (K.K. 3D close-up + Anonymous Caller card) ---- */
static void cs_draw_kk_portrait(H dc, int x, int y, int w, int h, U32 now) {
 int talk = (int)((now / 160u) % 5u);
 int mouth = talk == 1 ? 8 : talk == 2 ? 4 : talk == 4 ? 6 : 0;
 int nod = cs_sin256(cs_phase1024(now, 1800u)) * 12 / 256;
 int yaw = 8 + cs_sin256(cs_phase1024(now, 2800u)) * 14 / 256;
 int in_x = x + 12, in_y = y + 12, in_w = w - 24, in_h = h - 76;

 /* Native G Market card shell */
 shape(dc, 1, x + 3, y + 6, w, h, 26, rgb(110, 160, 197), rgb(110, 160, 197), 1);
 shape(dc, 1, x, y, w, h, 26, rgb(255, 253, 230), rgb(72, 117, 171), 3);
 /* Sky-blue inner portrait frame (RoundRect diameter 18 -> radius 9, border 2px) */
 shape(dc, 1, in_x, in_y, in_w, in_h, 18, rgb(176, 224, 242), rgb(110, 160, 197), 2);
 shape(dc, 2, in_x + in_w / 2 - 74, in_y + in_h / 2 - 72, 148, 148, 0, rgb(216, 244, 252), rgb(216, 244, 252), 1);

 /* Render the 3D K.K. Slider close-up + 3D red handset with rounded-corner clipping & non-DIB fallback */
 {
  int rx0 = in_x + 2, rx1 = in_x + in_w - 3;
  int ry0 = in_y - CS_BAR_H + 2, ry1 = in_y + in_h - CS_BAR_H - 3;
  int px0 = cs_clamp(rx0, 0, CS_STAGE_W - 1);
  int py0 = cs_clamp(ry0, 0, CS_STAGE_H - 1);
  int px1 = cs_clamp(rx1, 0, CS_STAGE_W - 1);
  int py1 = cs_clamp(ry1, 0, CS_STAGE_H - 1);
  if (px1 > px0 && py1 > py0) {
   int use_dib = (cs_dib_dc && cs_dib_px) ? 1 : 0;
   if (use_dib) {
    BitBlt(cs_dib_dc, px0, py0, px1 - px0 + 1, py1 - py0 + 1, dc, px0, py0 + CS_BAR_H, 0x00cc0020);
   }
   cs_nt = 0;
   cs_cam_cx = in_x + in_w / 2 - 6;
   cs_cam_cy = (use_dib ? (in_y - CS_BAR_H) : in_y) + in_h / 2 + 52;
   cs_cam_scale = 920;
   cs_cam_turn = 26;
   if (use_dib) {
    cs_clip_x0 = px0; cs_clip_y0 = py0; cs_clip_x1 = px1; cs_clip_y1 = py1;
    cs_rc_on = 1; cs_rc_x0 = rx0; cs_rc_y0 = ry0; cs_rc_x1 = rx1; cs_rc_y1 = ry1;
   } else {
    cs_clip_x0 = px0 + 2; cs_clip_y0 = py0 + CS_BAR_H + 2;
    cs_clip_x1 = px1 - 2; cs_clip_y1 = py1 + CS_BAR_H - 2;
    cs_rc_on = 1;
   }
   cs_h_on = 0; cs_o_on = 0;
   /* Torso shoulders + exact Page 1 K.K. head + 3D red handset held at ear */
   cs_kk_solid(0, 6, 0, 19, 24, 14, 0);
   cs_build_kk_head(0, 0, 0, yaw, nod, 0, (now % 3400u) < 130u ? 0 : 2, mouth);
   cs_kk_arm(vert(20, 4, 8), vert(28, -24, 18), 5);
   cs_kk_solid(28, -24, 19, 6, 5, 5, 0);
   cs_obj_begin(22, -30, 18, 18, 0, 212);
   cs_build_handset();
   cs_o_on = 0;
   if (use_dib) {
    cs_flush_3d(cs_dib_dc, 1);
    BitBlt(dc, px0, py0 + CS_BAR_H, px1 - px0 + 1, py1 - py0 + 1, cs_dib_dc, px0, py0, 0x00cc0020);
   } else {
    cs_flush_3d(dc, 0);
   }
   cs_rc_on = 0;
  }
 }

 /* Native G Market glossy nameplate box showing the connected Bluetooth phone's name */
 shape(dc, 1, x + 12, y + h - 54, w - 24, 42, 16, rgb(227, 255, 251), rgb(72, 117, 171), 2);
 label(dc, cs_user_name[0] ? cs_user_name : L("Driver"), x + 16, y + h - 52, w - 32, 38, 20, rgb(29, 61, 99), 1);
}

static void cs_draw_anon_portrait(H dc, int x, int y, int w, int h, U32 now) {
 int in_x = x + 12, in_y = y + 12, in_w = w - 24, in_h = h - 76;
 int cx = in_x + in_w / 2, cy = in_y + in_h / 2 + 8;
 int pulse = cs_sin256(cs_phase1024(now, 1500u)) * 4 / 256;

 shape(dc, 1, x + 3, y + 6, w, h, 26, rgb(110, 160, 197), rgb(110, 160, 197), 1);
 shape(dc, 1, x, y, w, h, 26, rgb(255, 253, 230), rgb(72, 117, 171), 3);
 shape(dc, 1, in_x, in_y, in_w, in_h, 18, rgb(186, 218, 242), rgb(110, 160, 197), 2);
 shape(dc, 2, cx - 72 - pulse, cy - 82 - pulse, 144 + pulse * 2, 144 + pulse * 2, 0, rgb(224, 242, 252), rgb(224, 242, 252), 1);

 shape(dc, 2, cx - 58, cy + 20, 116, 70, 0, rgb(64, 102, 148), rgb(29, 61, 99), 3);
 shape(dc, 0, cx - 12, cy - 2, 24, 28, 0, rgb(64, 102, 148), 0, 0);
 shape(dc, 2, cx - 36, cy - 66, 72, 74, 0, rgb(72, 117, 171), rgb(29, 61, 99), 3);
 shape(dc, 2, cx - 26, cy - 56, 22, 15, 0, rgb(118, 164, 212), rgb(118, 164, 212), 1);
 cs_draw_gmarket_text(dc, L("?"), cx - 22, cy - 50, 44, 52, 34, rgb(255, 254, 239), rgb(29, 61, 99), rgb(52, 86, 128));

 shape(dc, 1, x + 12, y + h - 54, w - 24, 42, 16, rgb(227, 255, 251), rgb(72, 117, 171), 2);
 if (cs_caller_sub[0]) {
  label(dc, cs_caller_name, x + 16, y + h - 53, w - 32, 23, 18, rgb(29, 61, 99), 1);
  label(dc, cs_caller_sub, x + 16, y + h - 30, w - 32, 16, 14, rgb(72, 117, 171), 0);
 } else {
  label(dc, cs_caller_name, x + 16, y + h - 52, w - 32, 38, 20, rgb(29, 61, 99), 1);
 }
}

/* ---- Square Toontown-Style Letterbox Shutters ---- */
static void cs_draw_square_shutters(H dc, int close256, int min_bar) {
 int top_h, bot_h, side_w, rx, ry, rw, rh;
 close256 = cs_clamp(close256, 0, 256);
 top_h = min_bar + (240 - min_bar) * close256 / 256;
 bot_h = top_h;
 side_w = 400 * close256 / 256;
 if (top_h > 0) shape(dc, 0, 0, 0, 800, top_h, 0, rgb(12, 16, 24), 0, 0);
 if (bot_h > 0) shape(dc, 0, 0, 480 - bot_h, 800, bot_h, 0, rgb(12, 16, 24), 0, 0);
 if (side_w > 0) {
  shape(dc, 0, 0, top_h, side_w, 480 - top_h - bot_h, 0, rgb(12, 16, 24), 0, 0);
  shape(dc, 0, 800 - side_w, top_h, side_w, 480 - top_h - bot_h, 0, rgb(12, 16, 24), 0, 0);
 }
 rx = side_w; ry = top_h; rw = 800 - side_w * 2; rh = 480 - top_h - bot_h;
 if (close256 > 4 && rw > 8 && rh > 8) {
  U32 rim = rgb(227, 255, 251);
  shape(dc, 0, rx, ry, rw, 4, 0, rim, 0, 0);
  shape(dc, 0, rx, ry + rh - 4, rw, 4, 0, rim, 0, 0);
  shape(dc, 0, rx, ry, 4, rh, 0, rim, 0, 0);
  shape(dc, 0, rx + rw - 4, ry, 4, rh, 0, rim, 0, 0);
 }
}

/* ---- Stage Buffers (Pre-renders Static Desk/Chair/Sky + Resting Phone Patch ONCE) ---- */
static void cs_ensure_stage_buffers(H dc) {
 if (!cs_dib_dc && !cs_dib_failed) {
  struct { U32 size; int w, h; unsigned short planes, bits; U32 comp, image, xppm, yppm, used, important, mask[3]; }
   bi = {40, CS_STAGE_W, -CS_STAGE_H, 1, 16, 3, 0, 0, 0, 0, 0, {0xf800, 0x07e0, 0x001f}};
  int k;
  cs_dib_deep = GetDeviceCaps(dc, 12) > 16;
  if (cs_dib_deep) { bi.bits = 32; bi.comp = 0; }
  cs_dib_bm = CreateDIBSection(dc, &bi, 0, &cs_dib_px, 0, 0);
  cs_dib_dc = cs_dib_bm ? CreateCompatibleDC(dc) : 0;
  if (!cs_dib_bm || !cs_dib_dc || !cs_dib_px) {
   if (cs_dib_bm) DeleteObject(cs_dib_bm);
   if (cs_dib_dc) DeleteDC(cs_dib_dc);
   cs_dib_bm = cs_dib_dc = 0; cs_dib_px = 0; cs_dib_failed = 1;
  } else {
   cs_dib_old = SelectObject(cs_dib_dc, cs_dib_bm);
   for (k = 0; k < 24; k++) {
    cs_pal565[k] = (unsigned short)(((cs_pal[k][0] >> 3) << 11) | ((cs_pal[k][1] >> 2) << 5) | (cs_pal[k][2] >> 3));
    cs_pal888[k] = (U32)cs_pal[k][2] | ((U32)cs_pal[k][1] << 8) | ((U32)cs_pal[k][0] << 16);
   }
  }
 }
 if (!cs_static_ready) {
  if (cs_static_bg.dc || cache_create(&cs_static_bg, dc, CS_STAGE_W, CS_STAGE_H)) {
   if (cs_dib_dc && cs_dib_px) {
    /* Bake sky + static 3D chair/K.K.-lower/desk into cs_static_bg via fast DIB rasterizer */
    cs_draw_sky_bg(cs_dib_dc, 0);
    cs_nt = 0;
    cs_set_stage_cam();
    cs_build_static_3d();
    cs_flush_3d(cs_dib_dc, 1);
    BitBlt(cs_static_bg.dc, 0, 0, CS_STAGE_W, CS_STAGE_H, cs_dib_dc, 0, 0, 0x00cc0020);
    /* Bake resting red phone base patch on top of cs_dib_dc -> cs_phone_still (30 KB!) */
    if (cs_phone_still.dc || cache_create(&cs_phone_still, dc, CS_PHONE_W, CS_PHONE_H)) {
     cs_nt = 0;
     cs_set_stage_cam();
     cs_obj_begin(50, 20, 34, -24, 0, 0);
     cs_build_phone_base();
     cs_o_on = 0;
     cs_flush_3d(cs_dib_dc, 1);
     BitBlt(cs_phone_still.dc, 0, 0, CS_PHONE_W, CS_PHONE_H, cs_dib_dc, CS_PHONE_X, CS_PHONE_Y, 0x00cc0020);
    }
   } else {
    /* Non-DIB GDI fallback still caches static background once! */
    cs_draw_sky_bg(cs_static_bg.dc, 0);
    cs_nt = 0;
    cs_set_stage_cam();
    cs_build_static_3d();
    cs_flush_3d(cs_static_bg.dc, 0);
   }
   cs_static_ready = 1;
  }
 }
}

static void cs_compute_pose(CS_POSE *p, U32 now, int *ring_now, int *bang_prog, int *clack_prog) {
 U32 age = now - cs_phase_at;
 int kx = -48, ky = 4, kz = 0;
 V3 rest_hand = vert(kx + 24, 14, 24);
 V3 cradle_hand = vert(42, 4, 34);
 V3 ear_hand = vert(kx + 28, ky - 24, kz + 18);

 *ring_now = 0; *bang_prog = -1; *clack_prog = -1;
 p->kk_x = kx; p->kk_y = ky; p->kk_z = kz;
 p->head_yaw = 0; p->head_pitch = 0; p->head_roll = 0;
 p->eye_mode = 2; p->mouth_open = 0; p->breathe = 0;
 p->r_hand = rest_hand;
 p->phone_hop = 0; p->phone_roll = 0;
 p->hs_held = 0; p->hs_hop = 0; p->hs_roll = 0;
 p->hs_x = 0; p->hs_y = 0; p->hs_z = 0; p->hs_yaw = 0; p->hs_pitch = 0;

 if (cs_state == CS_INTRO_OPEN || cs_state == CS_RINGING) {
  int br = cs_sin256(cs_phase1024(now, 2200u)) * 4 / 256;
  U32 rc = now % 1450u;
  p->breathe = br;
  p->head_pitch = 38 + br * 3;
  p->head_roll = cs_sin256(cs_phase1024(now, 4400u)) * 18 / 256;
  p->head_yaw = -14;
  p->eye_mode = 0;
  p->mouth_open = br > 1 ? 5 : 2;
  if (rc < 760u) {
   int vib = cs_sin256((int)((rc * 1024u) / 110u));
   int hop = cs_sin256((int)((rc * 512u) / 190u));
   if (hop < 0) hop = -hop;
   p->phone_hop = hop * 14 / 256;
   p->phone_roll = vib * 26 / 256;
   p->hs_hop = hop * 18 / 256 + 4;
   p->hs_roll = -vib * 38 / 256;
   *ring_now = 1;
  }
 } else if (cs_state == CS_ACCEPT_WAKE) {
  if (age < 280u) {
   int t = cs_ease_out(cs_prog256(age, 280u));
   p->head_pitch = cs_lerp(38, -14, t);
   p->head_yaw = cs_lerp(-14, 24, t);
   p->eye_mode = 1;
   p->mouth_open = 10;
   *bang_prog = t;
  } else if (age < 620u) {
   int t = cs_ease_inout(cs_prog256(age - 280u, 340u));
   p->head_pitch = cs_lerp(-14, 4, t);
   p->head_yaw = cs_lerp(24, 32, t);
   p->eye_mode = 1;
   p->r_hand.x = cs_lerp(rest_hand.x, cradle_hand.x, t);
   p->r_hand.y = cs_lerp(rest_hand.y, cradle_hand.y, t) - (t * (256 - t)) / 1024;
   p->r_hand.z = cs_lerp(rest_hand.z, cradle_hand.z, t);
  } else {
   int t = cs_ease_inout(cs_prog256(age - 620u, 340u));
   p->head_pitch = cs_lerp(4, 0, t);
   p->head_yaw = cs_lerp(32, 10, t);
   p->eye_mode = 2;
   p->r_hand.x = cs_lerp(cradle_hand.x, ear_hand.x, t);
   p->r_hand.y = cs_lerp(cradle_hand.y, ear_hand.y, t) - (t * (256 - t)) / 896;
   p->r_hand.z = cs_lerp(cradle_hand.z, ear_hand.z, t);
   p->hs_held = 1;
   p->hs_x = cs_lerp(50, kx + 22, t);
   p->hs_y = cs_lerp(6, ky - 30, t) - (t * (256 - t)) / 896;
   p->hs_z = cs_lerp(34, kz + 18, t);
   p->hs_roll = cs_lerp(0, 212, t);
   p->hs_yaw = cs_lerp(-24, 18, t);
  }
 } else if (cs_state == CS_ACTIVE_PORTRAITS_IN || cs_state == CS_ACTIVE || cs_state == CS_HANGUP_PORTRAITS) {
  p->head_yaw = 10;
  p->head_pitch = 0;
  p->eye_mode = 2;
  p->mouth_open = 0;
  p->r_hand = ear_hand;
  p->hs_held = 1;
  p->hs_x = kx + 22; p->hs_y = ky - 30; p->hs_z = kz + 18;
  p->hs_roll = 212; p->hs_yaw = 18;
 } else if (cs_state == CS_DECLINE_ANIM) {
  V3 lift_hand = vert(44, -20, 34);
  if (age < 320u) {
   int t = cs_ease_out(cs_prog256(age, 320u));
   p->head_pitch = cs_lerp(38, 0, t);
   p->head_yaw = cs_lerp(-14, 28, t);
   p->eye_mode = age < 180u ? 1 : 3;
   *bang_prog = t;
  } else if (age < 680u) {
   int t = cs_ease_inout(cs_prog256(age - 320u, 360u));
   p->head_yaw = 32; p->head_pitch = 6; p->eye_mode = 3;
   p->r_hand.x = cs_lerp(rest_hand.x, cradle_hand.x, t);
   p->r_hand.y = cs_lerp(rest_hand.y, cradle_hand.y, t);
   p->r_hand.z = cs_lerp(rest_hand.z, cradle_hand.z, t);
  } else if (age < 940u) {
   int t = cs_ease_out(cs_prog256(age - 680u, 260u));
   p->head_yaw = 32; p->head_pitch = 2; p->eye_mode = 3;
   p->r_hand.x = cs_lerp(cradle_hand.x, lift_hand.x, t);
   p->r_hand.y = cs_lerp(cradle_hand.y, lift_hand.y, t);
   p->r_hand.z = lift_hand.z;
   p->hs_held = 1;
   p->hs_x = p->r_hand.x + 8; p->hs_y = p->r_hand.y + 2; p->hs_z = p->r_hand.z + 2;
   p->hs_roll = cs_lerp(0, -34, t); p->hs_yaw = -24;
  } else if (age < 1140u) {
   int t = cs_ease_in(cs_prog256(age - 940u, 200u));
   p->head_yaw = 32; p->head_pitch = 8; p->eye_mode = 3;
   p->r_hand.x = cs_lerp(lift_hand.x, cradle_hand.x, t);
   p->r_hand.y = cs_lerp(lift_hand.y, cradle_hand.y, t);
   p->r_hand.z = cradle_hand.z;
   p->hs_held = 1;
   p->hs_x = p->r_hand.x + 8; p->hs_y = p->r_hand.y + 2; p->hs_z = p->r_hand.z + 2;
   p->hs_roll = cs_lerp(-34, 0, t); p->hs_yaw = -24;
  } else {
   int t = cs_ease_out(cs_prog256(age - 1140u, 320u));
   int jolt = age < 1260u ? (int)(1260u - age) * 6 / 120 : 0;
   p->head_yaw = cs_lerp(32, 0, t); p->head_pitch = cs_lerp(8, 20, t); p->eye_mode = 3;
   p->r_hand.x = cs_lerp(cradle_hand.x, rest_hand.x, t);
   p->r_hand.y = cs_lerp(cradle_hand.y, rest_hand.y, t);
   p->r_hand.z = cs_lerp(cradle_hand.z, rest_hand.z, t);
   p->phone_hop = jolt;
   if (age < 1380u) *clack_prog = cs_prog256(age - 1140u, 240u);
  }
 } else if (cs_state == CS_HANGUP_PUTDOWN || cs_state == CS_OUTRO_CLOSE) {
  if (cs_state == CS_HANGUP_PUTDOWN && age < 440u) {
   int t = cs_ease_inout(cs_prog256(age, 440u));
   p->head_yaw = cs_lerp(12, 30, t);
   p->head_pitch = cs_lerp(0, 8, t);
   p->eye_mode = 2;
   p->r_hand.x = cs_lerp(ear_hand.x, cradle_hand.x, t);
   p->r_hand.y = cs_lerp(ear_hand.y, cradle_hand.y, t) - (t * (256 - t)) / 1024;
   p->r_hand.z = cs_lerp(ear_hand.z, cradle_hand.z, t);
   p->hs_held = 1;
   p->hs_x = cs_lerp(kx + 22, 50, t);
   p->hs_y = cs_lerp(ky - 30, 6, t) - (t * (256 - t)) / 1024;
   p->hs_z = cs_lerp(kz + 18, 34, t);
   p->hs_roll = cs_lerp(212, 0, t);
   p->hs_yaw = cs_lerp(18, -24, t);
  } else {
   U32 a2 = cs_state == CS_HANGUP_PUTDOWN ? (age - 440u) : 320u;
   int t = cs_ease_out(cs_prog256(a2, 260u));
   p->head_yaw = cs_lerp(30, 0, t);
   p->head_pitch = cs_lerp(8, 4, t);
   p->eye_mode = 2;
   p->r_hand.x = cs_lerp(cradle_hand.x, rest_hand.x, t);
   p->r_hand.y = cs_lerp(cradle_hand.y, rest_hand.y, t);
   p->r_hand.z = cs_lerp(cradle_hand.z, rest_hand.z, t);
   if (cs_state == CS_HANGUP_PUTDOWN && a2 < 240u) *clack_prog = cs_prog256(a2, 240u);
  }
 }
}

/* Render dynamic 3D desk stage (fast: static bg blit + optional phone patch + moving parts only) */
static void cs_render_desk_stage(H dc, const CS_POSE *pose, U32 now) {
 int phone_still = (!pose->phone_hop && !pose->phone_roll && cs_phone_still.dc != 0);
 int s1 = 6 + cs_sin256(cs_phase1024(now, 1400u)) * 3 / 256;
 int s2 = 6 + cs_sin256(cs_phase1024(now, 1700u) + 320) * 3 / 256;

 cs_nt = 0;
 cs_set_stage_cam();
 if (!cs_static_ready) cs_build_static_3d();
 cs_build_dynamic_3d(pose, !phone_still);

 if (cs_dib_dc && cs_dib_px) {
  if (cs_static_ready && cs_static_bg.dc) {
   BitBlt(cs_dib_dc, 0, 0, CS_STAGE_W, CS_STAGE_H, cs_static_bg.dc, 0, 0, 0x00cc0020);
   if (phone_still) {
    BitBlt(cs_dib_dc, CS_PHONE_X, CS_PHONE_Y, CS_PHONE_W, CS_PHONE_H, cs_phone_still.dc, 0, 0, 0x00cc0020);
   }
  } else {
   cs_draw_sky_bg(cs_dib_dc, 0);
  }
  cs_sparkle(cs_dib_dc, 118, 74, s1, rgb(235, 253, 255));
  cs_sparkle(cs_dib_dc, 694, 86, s2, rgb(255, 255, 250));
  cs_flush_3d(cs_dib_dc, 1);
  BitBlt(dc, 0, CS_BAR_H, CS_STAGE_W, CS_STAGE_H, cs_dib_dc, 0, 0, 0x00cc0020);
 } else {
  POINT old;
  if (cs_static_ready && cs_static_bg.dc) {
   BitBlt(dc, 0, CS_BAR_H, CS_STAGE_W, CS_STAGE_H, cs_static_bg.dc, 0, 0, 0x00cc0020);
  } else {
   cs_draw_sky_bg(dc, CS_BAR_H);
  }
  cs_sparkle(dc, 118, CS_BAR_H + 74, s1, rgb(235, 253, 255));
  cs_sparkle(dc, 694, CS_BAR_H + 86, s2, rgb(255, 255, 250));
  SetViewportOrgEx(dc, 0, CS_BAR_H, &old);
  cs_flush_3d(dc, 0);
  SetViewportOrgEx(dc, old.x, old.y, 0);
 }
}

static void cs_draw_stage(H dc, U32 now) {
 CS_POSE pose;
 int ring_now = 0, bang_prog = -1, clack_prog = -1;
 int in_portraits = (cs_state == CS_ACTIVE_PORTRAITS_IN || cs_state == CS_ACTIVE || cs_state == CS_HANGUP_PORTRAITS);

 cs_ensure_stage_buffers(dc);
 cs_compute_pose(&pose, now, &ring_now, &bang_prog, &clack_prog);

 /* During active call & portrait slides, DO NOT rasterize the occluded 3D desk scene every frame!
  * Capture the resting "K.K. holding handset" desk frame ONCE into cs_prev_snap, then BitBlt it. */
 if (in_portraits) {
  if (!cs_active_bg_ready) {
   cs_render_desk_stage(dc, &pose, now);
   if (cs_prev_snap.dc || cache_create(&cs_prev_snap, dc, 800, 480)) {
    BitBlt(cs_prev_snap.dc, 0, CS_BAR_H, CS_STAGE_W, CS_STAGE_H, dc, 0, CS_BAR_H, 0x00cc0020);
    cs_active_bg_ready = 1;
   }
  } else if (cs_prev_snap.dc) {
   BitBlt(dc, 0, CS_BAR_H, CS_STAGE_W, CS_STAGE_H, cs_prev_snap.dc, 0, CS_BAR_H, 0x00cc0020);
  } else {
   cs_draw_sky_bg(dc, CS_BAR_H);
  }
 } else {
  cs_render_desk_stage(dc, &pose, now);
 }

 /* Comic 2D overlays on top of the 3D scene */
 if (cs_state == CS_INTRO_OPEN || cs_state == CS_RINGING) {
  cs_draw_snooze_zs(dc, now);
  if (ring_now) cs_draw_ring_waves(dc, 494, 240 - pose.phone_hop, now);
 }
 if (bang_prog >= 0) cs_draw_alert_bang(dc, 336, 108, bang_prog);
 if (clack_prog >= 0) cs_draw_clack_star(dc, 494, 214, clack_prog);

 /* Permanent cinematic top/bottom black letterbox bars */
 shape(dc, 0, 0, 0, 800, CS_BAR_H, 0, rgb(12, 16, 24), 0, 0);
 shape(dc, 0, 0, 480 - CS_BAR_H, 800, CS_BAR_H, 0, rgb(12, 16, 24), 0, 0);

 /* Top letterbox caption */
 {
  const W *hdr = cs_state == CS_RINGING || cs_state == CS_INTRO_OPEN ? L("INCOMING CALL")
               : cs_state == CS_ACTIVE || cs_state == CS_ACTIVE_PORTRAITS_IN ? L("ON CALL")
               : cs_state == CS_DECLINE_ANIM ? L("CALL DECLINED")
               : cs_state == CS_HANGUP_PORTRAITS || cs_state == CS_HANGUP_PUTDOWN ? L("CALL ENDED")
               : L("ANSWERING...");
  W caller_line[112], *o = caller_line;
  label(dc, hdr, 20, 6, 220, 32, 18, rgb(193, 246, 246), 1);
  if (cs_caller_name[0]) {
   o = controller_copy(o, cs_caller_name);
   if (cs_caller_sub[0]) { o = controller_copy(o, L("  -  ")); controller_copy(o, cs_caller_sub); }
   label(dc, caller_line, 236, 6, 450, 32, 18, rgb(255, 254, 239), 1);
  }
  if (cs_demo) label(dc, L("PREVIEW"), 690, 8, 94, 28, 14, rgb(146, 174, 206), 1);
 }

 /* Native G Market puffy Accept / Decline buttons when ringing */
 if (cs_state == CS_RINGING) {
  cs_puffy_pill(dc, 146, 366, 214, 56, 0, L("Accept"));
  cs_puffy_pill(dc, 440, 366, 214, 56, 1, L("Decline"));
 }

 /* Active call dual G Market portraits */
 if (in_portraits) {
  U32 age = now - cs_phase_at;
  int slide = 256, lx, rx;
  if (cs_state == CS_ACTIVE_PORTRAITS_IN) slide = cs_ease_back(cs_prog256(age, 420u));
  else if (cs_state == CS_HANGUP_PORTRAITS) slide = 256 - cs_ease_in(cs_prog256(age, 380u));
  lx = cs_lerp(-310, 54, slide);
  rx = cs_lerp(830, 466, slide);
  cs_draw_kk_portrait(dc, lx, 64, 280, 280, now);
  cs_draw_anon_portrait(dc, rx, 64, 280, 280, now);

  /* Animated audio link & call timer pill in G Market cream/blue style */
  if (slide > 180) {
   int k, wave_shift = (int)((now / 90u) & 3u);
   W tbuf[20], *o = tbuf;
   U32 secs = cs_call_connected_at ? (now - cs_call_connected_at) / 1000u : 0u;
   U32 mm = (secs / 60u) % 100u, ss = secs % 60u;
   for (k = 0; k < 5; k++) {
    int dot_x = 352 + k * 22;
    int dot_y = 186 + cs_sin256((k * 180 + wave_shift * 256) & 1023) * 8 / 256;
    shape(dc, 2, dot_x, dot_y, 10, 10, 0, rgb(227, 255, 251), rgb(72, 117, 171), 2);
   }
   if (mm < 10) *o++ = '0'; o = controller_number(o, (int)mm); *o++ = ':';
   if (ss < 10) *o++ = '0'; controller_number(o, (int)ss);
   shape(dc, 1, 350, 222, 100, 34, 16, rgb(255, 253, 230), rgb(72, 117, 171), 2);
   label(dc, tbuf, 352, 224, 96, 30, 18, rgb(29, 61, 99), 1);
  }

  /* Centered native G Market puffy Hang up button */
  if (cs_state == CS_ACTIVE) {
   cs_puffy_pill(dc, 290, 366, 220, 56, 1, L("Hang up"));
  }
 }
}

/* ---- Master Draw Hook (called from scene.c WM_PAINT) ---- */
static void gm_call_cs_draw(H dc) {
 U32 now = GetTickCount(), age = now - cs_phase_at;
 if (cs_state == CS_IDLE) return;
 cs_last_paint_at = now;
 cs_dirty = 0;

 if (cs_capture_needed) {
  cs_capture_needed = 0;
  if ((cs_state == CS_INTRO_CLOSE || cs_state == CS_OUTRO_OPEN) &&
      (cs_prev_snap.dc || cache_create(&cs_prev_snap, dc, 800, 480))) {
   BitBlt(cs_prev_snap.dc, 0, 0, 800, 480, dc, 0, 0, 0x00cc0020);
  }
 }

 if (cs_state == CS_INTRO_CLOSE) {
  int t = cs_ease_in(cs_prog256(age, 440u));
  if (cs_prev_snap.dc) BitBlt(dc, 0, 0, 800, 480, cs_prev_snap.dc, 0, 0, 0x00cc0020);
  cs_draw_square_shutters(dc, t, 0);
  return;
 }
 if (cs_state == CS_INTRO_HOLD || cs_state == CS_OUTRO_HOLD) {
  shape(dc, 0, 0, 0, 800, 480, 0, rgb(12, 16, 24), 0, 0);
  return;
 }
 if (cs_state == CS_INTRO_OPEN) {
  int t = 256 - cs_ease_out(cs_prog256(age, 480u));
  cs_draw_stage(dc, now);
  cs_draw_square_shutters(dc, t, CS_BAR_H);
  return;
 }
 if (cs_state == CS_OUTRO_CLOSE) {
  int t = cs_ease_in(cs_prog256(age, 400u));
  cs_draw_stage(dc, now);
  cs_draw_square_shutters(dc, t, CS_BAR_H);
  return;
 }
 if (cs_state == CS_OUTRO_OPEN) {
  int t = 256 - cs_ease_out(cs_prog256(age, 420u));
  if (cs_prev_snap.dc) BitBlt(dc, 0, 0, 800, 480, cs_prev_snap.dc, 0, 0, 0x00cc0020);
  cs_draw_square_shutters(dc, t, 0);
  return;
 }
 cs_draw_stage(dc, now);
}

/* ---- Touch Handler ---- */
static int gm_call_cs_tap(int x, int y) {
 U32 now = GetTickCount();
 if (cs_state == CS_IDLE) return 0;
 if (cs_state == CS_RINGING) {
  if (x >= 146 && x < 360 && y >= 362 && y < 428) {
   if (!cs_demo) {
    if (bt_owner_thread) { bt_pending_op = AB_ANSWER; bt_pending_arg = 0; }
    else bluetooth_owner_call(AB_ANSWER, 0);
   } else gm_ui_sound(GM_SFX_SELECT);
   cs_call_connected_at = now;
   cs_set_state(CS_ACCEPT_WAKE, now);
   return 1;
  }
  if (x >= 440 && x < 654 && y >= 362 && y < 428) {
   if (!cs_demo) {
    if (bt_owner_thread) { bt_pending_op = AB_HANGUP; bt_pending_arg = 0; }
    else bluetooth_owner_call(AB_HANGUP, 0);
    cs_cooldown_until = now + 2500u;
   } else gm_ui_sound(GM_SFX_BACK);
   cs_set_state(CS_DECLINE_ANIM, now);
   return 1;
  }
  return 1;
 }
 if (cs_state == CS_ACTIVE) {
  if (x >= 290 && x < 510 && y >= 362 && y < 428) {
   if (!cs_demo) {
    if (bt_owner_thread) { bt_pending_op = AB_HANGUP; bt_pending_arg = 0; }
    else bluetooth_owner_call(AB_HANGUP, 0);
    cs_cooldown_until = now + 2500u;
   } else gm_ui_sound(GM_SFX_BACK);
   cs_set_state(CS_HANGUP_PORTRAITS, now);
   return 1;
  }
  return 1;
 }
 return 1;
}

/* ---- State Machine Tick & Live Bluetooth Call Observer ---- */
static void gm_call_cs_poll(U32 now) {
 U32 age = now - cs_phase_at;
 U32 cur_st = cs_bt_call_state(now);
 int fg;

 if (cs_state == CS_IDLE) {
  if (cur_st != 0xfffffffeu) {
   int cooled = !cs_cooldown_until || (int)(now - cs_cooldown_until) >= 0;
   if (cooled && (cur_st == 4u || cur_st == 5u) && cs_last_seen_bt_state != 4u && cs_last_seen_bt_state != 5u) {
    gm_call_cs_start(0, now);
   }
   cs_last_seen_bt_state = cur_st;
  }
  return;
 }

 /* Track foreground / OEM-BT focus loss & return even if WM_ACTIVATE isn't hooked */
 fg = cs_demo || cs_is_foreground();
 if (!fg && !cs_bg_since) {
  gm_call_cs_on_activate(0, now);
 } else if (fg && cs_bg_since) {
  gm_call_cs_on_activate(1, now);
  if (cs_state == CS_IDLE) return;
 }

 if (!cs_demo && (cs_state == CS_RINGING || cs_state == CS_ACCEPT_WAKE || cs_state == CS_ACTIVE_PORTRAITS_IN || cs_state == CS_ACTIVE)) {
  cs_format_caller();
 }

 if (!cs_demo) {
  if (cur_st != 0xfffffffeu) {
   cs_bt_last_fresh_at = now;
   cs_last_seen_bt_state = cur_st;
  } else if ((U32)(now - cs_bt_last_fresh_at) >= 8000u || (!bt_owner_available && (U32)(now - cs_bt_last_fresh_at) >= 4000u)) {
   logline(L("Call cutscene: Bluetooth call state stale; closing safely."));
   cs_cooldown_until = now + 2500u;
   if (!fg) { cs_finish_idle(now); return; }
   if (cs_state == CS_ACTIVE || cs_state == CS_ACTIVE_PORTRAITS_IN) cs_set_state(CS_HANGUP_PORTRAITS, now);
   else if (cs_state < CS_OUTRO_CLOSE) cs_set_state(CS_OUTRO_CLOSE, now);
   return;
  }

  /* If hidden behind OEM BT popup, skip invisible animations and clean up immediately on call end */
  if (!fg) {
   if (cur_st == 255u) {
    logline(L("Call cutscene: call ended in background; releasing."));
    cs_finish_idle(now);
    return;
   }
   if (cur_st == 0u && (cs_state == CS_INTRO_CLOSE || cs_state == CS_INTRO_HOLD || cs_state == CS_INTRO_OPEN || cs_state == CS_RINGING)) {
    if (!cs_call_connected_at) cs_call_connected_at = now;
    cs_set_state(CS_ACTIVE, now);
    return;
   }
  }

  /* Live BT call state reactions across all active phases */
  if (cur_st != 0xfffffffeu) {
   if (cs_state == CS_INTRO_CLOSE || cs_state == CS_INTRO_HOLD || cs_state == CS_INTRO_OPEN) {
    if (cur_st == 255u && age > 200u) {
     if (cs_state == CS_INTRO_OPEN) cs_set_state(CS_OUTRO_CLOSE, now);
     else cs_set_state(CS_OUTRO_OPEN, now);
     return;
    }
    if (cur_st == 0u && cs_state == CS_INTRO_OPEN && age >= 480u) {
     cs_call_connected_at = now;
     cs_set_state(CS_ACCEPT_WAKE, now);
     return;
    }
   } else if (cs_state == CS_RINGING) {
    if (cur_st == 0u) { cs_call_connected_at = now; cs_set_state(CS_ACCEPT_WAKE, now); return; }
    if (cur_st == 255u && age > 400u) { cs_set_state(CS_OUTRO_CLOSE, now); return; }
    if (age > 90000u) {
     logline(L("Call cutscene: ring timeout; closing."));
     cs_cooldown_until = now + 2500u;
     cs_set_state(CS_OUTRO_CLOSE, now);
     return;
    }
   } else if (cs_state == CS_ACCEPT_WAKE) {
    if (cur_st == 255u && age > 400u) {
     cs_set_state(age >= 620u ? CS_HANGUP_PUTDOWN : CS_OUTRO_CLOSE, now);
     return;
    }
   } else if (cs_state == CS_ACTIVE_PORTRAITS_IN) {
    if (cur_st == 255u && age > 200u) { cs_set_state(CS_HANGUP_PORTRAITS, now); return; }
   } else if (cs_state == CS_ACTIVE) {
    if (cur_st == 255u && age > 400u) { cs_set_state(CS_HANGUP_PORTRAITS, now); return; }
   }
  }
 }

 age = now - cs_phase_at;
 if (cs_state == CS_INTRO_CLOSE && age >= 440u) cs_set_state(CS_INTRO_HOLD, now);
 else if (cs_state == CS_INTRO_HOLD && age >= 140u) cs_set_state(CS_INTRO_OPEN, now);
 else if (cs_state == CS_INTRO_OPEN && age >= 480u) cs_set_state(CS_RINGING, now);
 else if (cs_state == CS_ACCEPT_WAKE && age >= 960u) cs_set_state(CS_ACTIVE_PORTRAITS_IN, now);
 else if (cs_state == CS_ACTIVE_PORTRAITS_IN && age >= 420u) cs_set_state(CS_ACTIVE, now);
 else if (cs_state == CS_DECLINE_ANIM && age >= 1460u) cs_set_state(CS_OUTRO_CLOSE, now);
 else if (cs_state == CS_HANGUP_PORTRAITS && age >= 380u) cs_set_state(CS_HANGUP_PUTDOWN, now);
 else if (cs_state == CS_HANGUP_PUTDOWN && age >= 700u) cs_set_state(CS_OUTRO_CLOSE, now);
 else if (cs_state == CS_OUTRO_CLOSE && age >= 400u) cs_set_state(CS_OUTRO_HOLD, now);
 else if (cs_state == CS_OUTRO_HOLD && age >= 120u) cs_set_state(CS_OUTRO_OPEN, now);
 else if (cs_state == CS_OUTRO_OPEN && age >= 420u) cs_finish_idle(now);
}

#endif
