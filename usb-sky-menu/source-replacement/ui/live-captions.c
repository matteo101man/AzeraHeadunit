/* Live Captions (CC): backed by AzeraSTT.exe loading \DiskB\Models\azera-stt-int8.bin
 * directly off the USB flash drive.
 *
 * Design:
 *  - Starts OFF by default (zero boot RAM/CPU overhead until the user taps CC).
 *  - Tapping the CC pill cycles: Off -> Auto -> Mic -> Audio -> Off.
 *  - Lazily maps "AzeraSTT.Control.v1" and spawns AzeraSTT.exe via gm_boot_sibling
 *    with a 3 s retry throttle if the worker exits.
 *  - Clean mic arbitration:
 *      * gm_stt_mic_busy() tells ui/kk-listen.c to yield waveIn immediately.
 *      * pause_mic yields waveIn immediately during BT calls, backup camera,
 *        hold-to-talk / ChatGPT voice, factory voice, or Settings > Microphone.
 *  - Lock-free seqlock reader with full 1/2/3/4-byte UTF-8 -> UTF-16 (W) decoder
 *    supporting accented European letters and Hangul/BMP scripts. */
#ifndef GM_LIVE_CAPTIONS_C
#define GM_LIVE_CAPTIONS_C

#include "../stt/stt-shared.h"

static int gm_call_cs_active(void);

/* Home CC pill (open bottom-right sky, clear of K.K., weather, and nav bar) */
#define GM_STT_HOME_PX 674
#define GM_STT_HOME_PY 374
#define GM_STT_HOME_PW 108
#define GM_STT_HOME_PH 38

/* Home 2-line Live Caption Card (upper-right sky above K.K., clear of clock & weather) */
#define GM_STT_CARD_X  218
#define GM_STT_CARD_Y  132
#define GM_STT_CARD_W  564
#define GM_STT_CARD_H  86

/* FM Radio (page 17) & Decades (page 32) header CC pill & live caption strip */
#define GM_STT_HDR_PX  674
#define GM_STT_HDR_PY  10
#define GM_STT_HDR_PW  108
#define GM_STT_HDR_PH  36
#define GM_STT_HDR_SX  180
#define GM_STT_HDR_SY  6
#define GM_STT_HDR_SW  486
#define GM_STT_HDR_SH  46

static GM_STT_SHARED *gm_stt;
static H gm_stt_map;
static int gm_stt_enabled;
static U32 gm_stt_src = GM_STT_SRC_AUTO;
static U32 gm_stt_started_at;
static U32 gm_stt_starts;
static U32 gm_stt_seen_seq;
static U32 gm_stt_seen_state = 0xffffffffu;
static U32 gm_stt_seen_asrc = 0xffffffffu;
static U32 gm_stt_seen_rtf = 0xffffffffu;
static int gm_stt_seen_paused = -1;
static int gm_stt_logged_state = -1;
static int gm_stt_no_exe;
static int gm_stt_bubble_dirty;
static int gm_stt_pill_dirty;
static int gm_stt_last_home_card;
static W gm_stt_wcap[140];
static U32 gm_stt_wcap_len;
static char gm_stt_raw[GM_STT_CAP_MAX];

/* UTF-8 -> UTF-16 (W) decoder: supports 1/2/3-byte BMP (including àéíóúçñ & Hangul) + 4-byte surrogate pairs */
static U32 gm_stt_utf8_to_w(const char *src, U32 slen, W *dst, U32 dcap) {
 U32 i = 0, o = 0;
 if (!dcap) return 0;
 while (i < slen && src[i] && o + 1 < dcap) {
  unsigned char c0 = (unsigned char)src[i];
  if (c0 < 0x80u) {
   dst[o++] = (c0 < 0x20u && c0 != '\n') ? (W)' ' : (W)c0;
   i++;
  } else if ((c0 & 0xe0u) == 0xc0u && i + 1 < slen) {
   unsigned char c1 = (unsigned char)src[i + 1];
   if ((c1 & 0xc0u) == 0x80u) {
    U32 cp = ((U32)(c0 & 0x1fu) << 6) | (U32)(c1 & 0x3fu);
    dst[o++] = (cp >= 0x80u) ? (W)cp : (W)'?';
    i += 2;
   } else {
    i++;
   }
  } else if ((c0 & 0xf0u) == 0xe0u && i + 2 < slen) {
   unsigned char c1 = (unsigned char)src[i + 1];
   unsigned char c2 = (unsigned char)src[i + 2];
   if ((c1 & 0xc0u) == 0x80u && (c2 & 0xc0u) == 0x80u) {
    U32 cp = ((U32)(c0 & 0x0fu) << 12) | ((U32)(c1 & 0x3fu) << 6) | (U32)(c2 & 0x3fu);
    dst[o++] = (cp >= 0x800u && !(cp >= 0xd800u && cp <= 0xdfffu)) ? (W)cp : (W)'?';
    i += 3;
   } else {
    i++;
   }
  } else if ((c0 & 0xf8u) == 0xf0u && i + 3 < slen) {
   unsigned char c1 = (unsigned char)src[i + 1];
   unsigned char c2 = (unsigned char)src[i + 2];
   unsigned char c3 = (unsigned char)src[i + 3];
   if ((c1 & 0xc0u) == 0x80u && (c2 & 0xc0u) == 0x80u && (c3 & 0xc0u) == 0x80u) {
    U32 cp = ((U32)(c0 & 0x07u) << 18) | ((U32)(c1 & 0x3fu) << 12) | ((U32)(c2 & 0x3fu) << 6) | (U32)(c3 & 0x3fu);
    if (cp >= 0x10000u && cp <= 0x10ffffu && o + 2 < dcap) {
     cp -= 0x10000u;
     dst[o++] = (W)(0xd800u + (cp >> 10));
     dst[o++] = (W)(0xdc00u + (cp & 0x3ffu));
    }
    i += 4;
   } else {
    i++;
   }
  } else {
   i++;
  }
 }
 dst[o] = 0;
 return o;
}

/* Mic arbitration for ui/kk-listen.c: 1 when AzeraSTT wants or currently holds waveIn. */
static int gm_stt_mic_busy(void) {
 if (gm_stt && gm_stt->mic_open) return 1;
 if (!gm_stt_enabled) return 0;
 if (gm_stt_src == GM_STT_SRC_MIC) return 1;
 if (gm_stt_src == GM_STT_SRC_AUTO && (!gm_stt || gm_stt->active_src != GM_STT_SRC_TAP)) return 1;
 return 0;
}

static int gm_stt_should_pause_mic(void) {
 int bt_call = gm_call_cs_active() ||
  (bt_owner_available && bt_route_state_ready && bt_route_call_state != 255u);
 int voice_busy = gm_cv_mic_busy() ||
  !(gm_ui_voice.phase == GM_VC_EMPTY || gm_ui_voice.phase == GM_VC_IDLE || gm_ui_voice.phase == GM_VC_QUIESCED);
 return bt_call || gm_cam.showing || voice_busy || (gm_page == 19);
}

static int gm_stt_ensure_map(void) {
 if (gm_stt) return 1;
 if (!gm_stt_map)
  gm_stt_map = CreateFileMappingW((H)0xffffffffu, 0, 4, 0, (U32)sizeof(GM_STT_SHARED), L("AzeraSTT.Control.v1"));
 if (gm_stt_map)
  gm_stt = (GM_STT_SHARED *)MapViewOfFile(gm_stt_map, 2, 0, 0, (U32)sizeof(GM_STT_SHARED));
 if (!gm_stt) return 0;
 if (gm_stt->magic != GM_STT_MAGIC || gm_stt->size != (U32)sizeof(GM_STT_SHARED)) {
  volatile unsigned char *z = (volatile unsigned char *)gm_stt;
  U32 k;
  for (k = 0; k < (U32)sizeof(GM_STT_SHARED); k++) z[k] = 0;
  gm_stt->magic = GM_STT_MAGIC;
  gm_stt->size = (U32)sizeof(GM_STT_SHARED);
 }
 return 1;
}

static void gm_stt_maybe_spawn(U32 now) {
 W exe[280];
 struct { H proc, thr; U32 pid, tid; } pi = {0, 0, 0, 0};
 if (!gm_stt || !gm_stt_enabled) return;
 if (gm_stt->alive && (int)(now - gm_stt->alive) <= 4000) return;
 if (gm_stt_starts >= 6u) return;
 if (gm_stt_started_at && (U32)(now - gm_stt_started_at) < 3000u) return;
 gm_stt_started_at = now | 1u;
 if (!gm_boot_sibling(exe, L("AzeraSTT.exe")) || GetFileAttributesW(exe) == 0xffffffffu) {
  if (!gm_stt_no_exe) {
   gm_stt_no_exe = 1;
   gm_stt_bubble_dirty = 1;
   gm_stt_pill_dirty = 1;
   logline(L("Live Captions: AzeraSTT.exe not found next to GMarket.exe."));
  }
  return;
 }
 gm_stt_no_exe = 0;
 gm_stt_starts++;
 gm_stt->quit = 0u;
 gm_stt->alive = now | 1u;
 if (CreateProcessW(exe, 0, 0, 0, 0, 0, 0, 0, 0, &pi)) {
  if (pi.proc) CloseHandle(pi.proc);
  if (pi.thr) CloseHandle(pi.thr);
  logline(L("Live Captions: AzeraSTT.exe started."));
 } else {
  logline(L("Live Captions: AzeraSTT.exe could not be started."));
 }
}

/* Cycle CC mode on tap: Off -> Auto -> Mic -> Audio -> Off */
static void gm_stt_cycle(U32 now) {
 int was_on = gm_stt_enabled;
 if (!gm_stt_enabled) {
  gm_stt_enabled = 1;
  gm_stt_src = GM_STT_SRC_AUTO;
  gm_stt_starts = 0;
  gm_stt_started_at = 0;
  gm_stt_no_exe = 0;
 } else if (gm_stt_src == GM_STT_SRC_AUTO) {
  gm_stt_src = GM_STT_SRC_MIC;
 } else if (gm_stt_src == GM_STT_SRC_MIC) {
  gm_stt_src = GM_STT_SRC_TAP;
 } else {
  gm_stt_enabled = 0;
  gm_stt_src = GM_STT_SRC_AUTO;
 }

 if (gm_stt_enabled) {
  if (gm_stt_mic_busy()) kk_mic_close();
  if (gm_stt_ensure_map()) {
   gm_stt->viewer = now | 1u;
   gm_stt->quit = 0u;
   gm_stt->want_src = gm_stt_src;
   gm_stt->pause_mic = gm_stt_should_pause_mic() ? 1u : 0u;
   gm_stt->want = 1u;
   if (!was_on) {
    gm_stt->clear_seq = gm_stt->clear_seq + 1u;
    gm_stt_wcap[0] = 0;
    gm_stt_wcap_len = 0;
   }
   gm_stt_maybe_spawn(now);
  }
 } else if (gm_stt) {
  gm_stt->viewer = now | 1u;
  gm_stt->want = 0u;
  gm_stt_wcap[0] = 0;
  gm_stt_wcap_len = 0;
 }

 gm_stt_seen_state = 0xffffffffu;
 gm_stt_seen_asrc = 0xffffffffu;
 gm_stt_seen_rtf = 0xffffffffu;
 gm_stt_seen_paused = -1;
 gm_stt_bubble_dirty = 1;
 gm_stt_pill_dirty = 1;
 logline(!gm_stt_enabled ? L("Live Captions: Off") :
  gm_stt_src == GM_STT_SRC_AUTO ? L("Live Captions: Auto") :
  gm_stt_src == GM_STT_SRC_MIC ? L("Live Captions: Mic") :
  L("Live Captions: Audio"));
}

/* Periodic poll from UI timer. Returns 1 when caption text or status changed. */
static int gm_stt_poll(U32 now) {
 int changed = 0, paused;
 U32 st, asrc, rtf10;
 if (!gm_stt_enabled && !gm_stt) return 0;
 if (gm_stt_enabled && !gm_stt_ensure_map()) return 0;
 if (!gm_stt) return 0;

 gm_stt->viewer = now | 1u;
 paused = gm_stt_should_pause_mic();
 gm_stt->pause_mic = paused ? 1u : 0u;
 gm_stt->want = gm_stt_enabled ? 1u : 0u;
 gm_stt->want_src = gm_stt_src;

 if (!gm_stt_enabled) return 0;

 gm_stt_maybe_spawn(now);

 st = gm_stt->state;
 asrc = gm_stt->active_src;
 rtf10 = gm_stt->rtf_milli / 10u;

 if ((int)st != gm_stt_logged_state) {
  gm_stt_logged_state = (int)st;
  logline(st == GM_STT_LOADING ? L("Live Captions: loading USB model...") :
   st == GM_STT_NO_MODEL ? L("Live Captions: \\DiskB\\Models\\azera-stt-int8.bin not found on USB.") :
   st == GM_STT_READY ? L("Live Captions: model ready.") :
   st == GM_STT_LISTENING ? L("Live Captions: listening.") :
   st == GM_STT_PAUSED ? L("Live Captions: paused.") :
   st == GM_STT_ERROR ? L("Live Captions: worker error.") :
   L("Live Captions: idle."));
 }

 if (st != gm_stt_seen_state || paused != gm_stt_seen_paused) {
  gm_stt_pill_dirty = 1;
  changed = 1;
 }
 if (asrc != gm_stt_seen_asrc || rtf10 != gm_stt_seen_rtf) {
  changed = 1;
 }
 gm_stt_seen_state = st;
 gm_stt_seen_asrc = asrc;
 gm_stt_seen_rtf = rtf10;
 gm_stt_seen_paused = paused;

 /* Lock-free seqlock snapshot (up to 4 retries) */
 {
  int tries;
  for (tries = 0; tries < 4; tries++) {
   U32 s1 = gm_stt->cap_seq;
   if (s1 & 1u) continue;
   if (s1 == gm_stt_seen_seq) break;
   {
    U32 len = gm_stt->cap_len;
    U32 k;
    if (len >= GM_STT_CAP_MAX) len = GM_STT_CAP_MAX - 1u;
    for (k = 0; k < len; k++) gm_stt_raw[k] = gm_stt->caption[k];
    gm_stt_raw[len] = 0;
    __asm__ volatile("" ::: "memory");
    if (gm_stt->cap_seq == s1) {
     gm_stt_seen_seq = s1;
     gm_stt_wcap_len = gm_stt_utf8_to_w(gm_stt_raw, len, gm_stt_wcap, 140u);
     changed = 1;
     break;
    }
   }
  }
 }

 if (changed) gm_stt_bubble_dirty = 1;
 return changed;
}

static void gm_stt_close(void) {
 if (gm_stt) {
  gm_stt->want = 0u;
  gm_stt->quit = 1u;
 }
 gm_stt_enabled = 0;
}

/* ---- Formatting & Drawing Helpers ---- */
static const W *gm_stt_pill_label(void) {
 if (!gm_stt_enabled) return L("CC: Off");
 if (gm_stt_src == GM_STT_SRC_MIC) return L("CC: Mic");
 if (gm_stt_src == GM_STT_SRC_TAP) return L("CC: Audio");
 return L("CC: Auto");
}

static const W *gm_stt_mode_badge(void) {
 if (gm_stt_src == GM_STT_SRC_MIC) return L("CC MIC");
 if (gm_stt_src == GM_STT_SRC_TAP) return L("CC AUDIO");
 return L("CC AUTO");
}

static U32 gm_stt_dot_color(U32 now) {
 if (gm_stt_no_exe) return rgb(196, 72, 62);
 if (!gm_stt || !gm_stt->alive || (int)(now - gm_stt->alive) > 5000) return rgb(225, 152, 32);
 if (gm_stt->state == GM_STT_NO_MODEL || gm_stt->state == GM_STT_ERROR) return rgb(196, 72, 62);
 if (gm_stt->state == GM_STT_LOADING || gm_stt->state == GM_STT_PAUSED || gm_stt->pause_mic) return rgb(225, 152, 32);
 return rgb(42, 158, 92);
}

static void gm_stt_status_text(W *out, U32 cap, U32 now) {
 W *o = out, *end = out + cap;
 if (!cap) return;
 out[0] = 0;
 if (gm_stt_no_exe) { gm_dec_cat_lim(out, end, L("AzeraSTT.exe not installed")); return; }
 if (!gm_stt || !gm_stt->alive || (int)(now - gm_stt->alive) > 5000) {
  gm_dec_cat_lim(out, end, L("Starting speech engine..."));
  return;
 }
 if (gm_stt->state == GM_STT_NO_MODEL) {
  gm_dec_cat_lim(out, end, L("Put azera-stt-int8.bin in USB\\Models"));
  return;
 }
 if (gm_stt->state == GM_STT_LOADING) {
  gm_dec_cat_lim(out, end, L("Loading USB model..."));
  return;
 }
 if (gm_stt->state == GM_STT_PAUSED || gm_stt->pause_mic) {
  gm_dec_cat_lim(out, end, L("Paused (mic in use)"));
  return;
 }
 if (gm_stt->state == GM_STT_ERROR) {
  o = gm_dec_cat_lim(o, end, L("STT error"));
  if (gm_stt->error && o + 12 < end) {
   o = gm_dec_cat_lim(o, end, L(" #"));
   controller_number(o, (int)gm_stt->error);
  }
  return;
 }
 if (gm_stt->active_src == GM_STT_SRC_TAP) o = gm_dec_cat_lim(o, end, L("Audio Tap"));
 else if (gm_stt->active_src == GM_STT_SRC_MIC) o = gm_dec_cat_lim(o, end, L("Cabin Mic"));
 else o = gm_dec_cat_lim(o, end, L("Listening..."));
 if (gm_stt->rtf_milli > 0u && o + 14 < end) {
  U32 r = gm_stt->rtf_milli;
  U32 ones = r / 1000u;
  U32 t1 = (r / 100u) % 10u;
  U32 t2 = (r / 10u) % 10u;
  o = gm_dec_cat_lim(o, end, L("  -  RTF "));
  o = controller_number(o, (int)ones);
  if (o + 3 < end) {
   *o++ = '.';
   *o++ = (W)('0' + t1);
   *o++ = (W)('0' + t2);
   *o = 0;
  }
 } else if (gm_stt->active_src) {
  gm_dec_cat_lim(o, end, L("  -  Listening..."));
 }
}

/* Tail-trim long rolling captions on a word boundary so the newest 2 lines always show. */
static void gm_stt_tail_view(W *out, U32 cap, U32 max_chars) {
 U32 start = 0, i, o = 0;
 if (!cap) return;
 out[0] = 0;
 if (!gm_stt_wcap_len) return;
 if (gm_stt_wcap_len > max_chars) {
  start = gm_stt_wcap_len - max_chars;
  while (start < gm_stt_wcap_len && gm_stt_wcap[start] != ' ' && start < gm_stt_wcap_len - max_chars + 14u)
   start++;
  while (start < gm_stt_wcap_len && gm_stt_wcap[start] == ' ') start++;
  if (start > 0 && o + 4 < cap) {
   out[o++] = '.'; out[o++] = '.'; out[o++] = '.'; out[o++] = ' ';
  }
 }
 for (i = start; i < gm_stt_wcap_len && o + 1 < cap; i++) out[o++] = gm_stt_wcap[i];
 out[o] = 0;
}

static void gm_stt_draw_text(H dc, const W *t, int x, int y, int w, int h, int size, int weight, U32 color, U32 flags) {
 RECT r;
 H f = font_for(t, -1, size, weight), old;
 if (!f) return;
 old = SelectObject(dc, f);
 SetBkMode(dc, 1);
 SetTextColor(dc, color);
 r.left = x; r.top = y; r.right = x + w; r.bottom = y + h;
 DrawTextW(dc, t, -1, &r, flags);
 SelectObject(dc, old);
}

static void gm_stt_draw_pill(H dc, int x, int y, int w, int h) {
 U32 now = GetTickCount();
 gm_puffy_button(dc, x, y, w, h, 1, gm_stt_enabled);
 if (gm_stt_enabled) {
  U32 dot = gm_stt_dot_color(now);
  shape(dc, 2, x + 10, y + (h - 3) / 2 - 4, 9, 9, 0, dot, rgb(29, 61, 99), 1);
  label(dc, gm_stt_pill_label(), x + 18, y, w - 22, h - 3, 14, rgb(29, 61, 99), 1);
 } else {
  label(dc, gm_stt_pill_label(), x, y, w, h - 3, 14, rgb(29, 61, 99), 1);
 }
}

/* Home CC pill (x=674, y=374, w=108, h=38) */
static void gm_stt_draw_home_pill(H dc) {
 gm_stt_draw_pill(dc, GM_STT_HOME_PX, GM_STT_HOME_PY, GM_STT_HOME_PW, GM_STT_HOME_PH);
}

static int gm_stt_home_tap(int x, int y, U32 now) {
 if (x >= GM_STT_HOME_PX - 4 && x < GM_STT_HOME_PX + GM_STT_HOME_PW + 4 &&
     y >= GM_STT_HOME_PY - 4 && y < GM_STT_HOME_PY + GM_STT_HOME_PH + 4) {
  gm_stt_cycle(now);
  look_at(x, y);
  gm_ui_sound(GM_SFX_SELECT);
  return 1;
 }
 return 0;
}

/* Home 2-line Live Caption Card (x=218, y=132, w=564, h=86; total visual bounds strictly <= y=218) */
static void gm_stt_draw_home_card(H dc) {
 U32 now = GetTickCount();
 W status[96], body[148];
 int x = GM_STT_CARD_X, y = GM_STT_CARD_Y, w = GM_STT_CARD_W, h = GM_STT_CARD_H;
 if (!gm_stt_enabled) return;

 /* Soft shadow + warm cream rounded card matching lyrics_bubble aesthetic */
 shape(dc, 1, x + 2, y + 2, w - 2, h - 2, 22, rgb(110, 160, 197), rgb(110, 160, 197), 1);
 shape(dc, 1, x, y, w - 2, h - 3, 22, rgb(255, 253, 230), rgb(72, 117, 171), 3);

 /* Top mini-status strip: [CC AUTO/MIC/AUDIO] + live status / RTF */
 shape(dc, 1, x + 12, y + 7, 86, 20, 10, rgb(218, 242, 252), rgb(72, 117, 171), 1);
 gm_stt_draw_text(dc, gm_stt_mode_badge(), x + 12, y + 7, 86, 20, 11, 700, rgb(29, 61, 99), 0x25);
 gm_stt_status_text(status, 96u, now);
 gm_stt_draw_text(dc, status, x + 106, y + 7, w - 122, 20, 12, 700, rgb(72, 117, 171), 0x24 | 0x8000 | 0x0800);

 /* Subtle divider */
 shape(dc, 0, x + 12, y + 30, w - 26, 1, 0, rgb(224, 218, 196), rgb(224, 218, 196), 1);

 /* Main 2-line live rolling transcript */
 if (gm_stt_wcap[0]) {
  gm_stt_tail_view(body, 148u, 88u);
  gm_stt_draw_text(dc, body, x + 14, y + 33, w - 30, 46, 19, 700, rgb(29, 61, 99), 0x0010 | 0x0800);
 } else {
  const W *hint = L("Waiting for speech...");
  if (gm_stt_no_exe) hint = L("Copy AzeraSTT.exe next to GMarket.exe.");
  else if (gm_stt && gm_stt->state == GM_STT_NO_MODEL) hint = L("Put azera-stt-int8.bin in \\DiskB\\Models on USB.");
  else if (gm_stt && gm_stt->state == GM_STT_LOADING) hint = L("Loading speech model from USB...");
  else if (gm_stt && (gm_stt->state == GM_STT_PAUSED || gm_stt->pause_mic)) hint = L("Microphone paused while call or voice is active.");
  else if (gm_stt && gm_stt->state == GM_STT_ERROR) hint = L("Speech engine unavailable.");
  gm_stt_draw_text(dc, hint, x + 14, y + 37, w - 30, 38, 16, 400, rgb(100, 134, 155), 0x24 | 0x8000 | 0x0800);
 }
}

/* Header CC pill + compact caption strip for FM Radio (page 17) and Decades (page 32) */
static void gm_stt_draw_header(H dc, const W *short_title) {
 U32 now = GetTickCount();
 gm_stt_draw_pill(dc, GM_STT_HDR_PX, GM_STT_HDR_PY, GM_STT_HDR_PW, GM_STT_HDR_PH);
 if (!gm_stt_enabled) return;

 gm_stt_draw_text(dc, short_title, 14, 10, 160, 38, 22, 700, rgb(29, 61, 99), 0x24 | 0x8000);
 shape(dc, 1, GM_STT_HDR_SX, GM_STT_HDR_SY, GM_STT_HDR_SW, GM_STT_HDR_SH, 16, rgb(255, 253, 230), rgb(72, 117, 171), 2);
 if (gm_stt_wcap[0]) {
  W body[148];
  gm_stt_tail_view(body, 148u, 78u);
  gm_stt_draw_text(dc, body, GM_STT_HDR_SX + 10, GM_STT_HDR_SY + 4, GM_STT_HDR_SW - 20, GM_STT_HDR_SH - 8, 15, 700, rgb(29, 61, 99), 0x0010 | 0x0800);
 } else {
  W status[96];
  gm_stt_status_text(status, 96u, now);
  gm_stt_draw_text(dc, status, GM_STT_HDR_SX + 10, GM_STT_HDR_SY + 4, GM_STT_HDR_SW - 20, GM_STT_HDR_SH - 8, 14, 700, rgb(72, 117, 171), 0x24 | 0x8000 | 0x0800);
 }
}

static int gm_stt_header_tap(int x, int y, U32 now) {
 if (x >= GM_STT_HDR_PX - 4 && x < GM_STT_HDR_PX + GM_STT_HDR_PW + 4 &&
     y >= GM_STT_HDR_PY - 4 && y < GM_STT_HDR_PY + GM_STT_HDR_PH + 6) {
  gm_stt_cycle(now);
  gm_ui_sound(GM_SFX_SELECT);
  return 1;
 }
 return 0;
}

#endif /* GM_LIVE_CAPTIONS_C */
