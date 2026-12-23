/* Karaoke lyrics: UltraStar .txt and (enhanced) LRC -> timed lines of syllables.
 *
 * UltraStar (usdx.eu/format): "#KEY:value" headers (#TITLE #ARTIST #MP3/#AUDIO
 * #BPM #GAP, decimal comma allowed), note lines "<type> <beat> <length> <pitch>
 * <text>" (types : * F R G), "- <beat>" ends a lyric line, "E" ends the song,
 * duets "P1"/"P2" (only P1 is shown). Time ms = GAP + beat * 15000 / BPM.
 * LRC: "[mm:ss.xx]text" lines (several leading stamps allowed), "[ti:]",
 * "[ar:]", "[offset:ms]"; enhanced LRC "<mm:ss.xx>word" gives per-word times.
 * Text is UTF-8 (BOM optional) or, if that is invalid, Windows-1252 (Latin-1).
 * Pure C, no allocation, no CE calls: tested on the PC (tests/karaoke_host.c). */
#ifndef GM_KARAOKE_LYRICS_H
#define GM_KARAOKE_LYRICS_H
#define KL_MAX_SYL 4096
#define KL_MAX_LINES 640
#define KL_POOL 49152
enum{KL_NONE,KL_ULTRASTAR,KL_LRC};
typedef struct{unsigned start,end;unsigned short off,len;unsigned short line;} KL_SYL;
typedef struct{unsigned start,end;unsigned short first,count;} KL_LINE;
typedef struct{
 int kind;unsigned nsyl,nline,pool_used,duration_ms;
 unsigned short title[96],artist[96],audio[128];
 unsigned short pool[KL_POOL];KL_SYL syl[KL_MAX_SYL];KL_LINE line[KL_MAX_LINES];
} KL_SONG;
/* Parse a whole file already in memory. Returns 1 when at least one line of
 * timed lyrics was found. Never reads past n. */
int kl_parse(KL_SONG*s,const unsigned char*text,unsigned n,int kind_hint);
/* Index of the line to show at time t (ms) with configurable pre-entry lead-in
 * (lead_ms) and post-end hold (hold_ms). Returns -1 before the first line's
 * lead-in window, during instrumental gaps, and after the final line's hold. */
int kl_line_at_ex(const KL_SONG*s,unsigned t,unsigned lead_ms,unsigned hold_ms);
/* Karaoke default: kl_line_at_ex(s, t, 2500u, 300u). */
int kl_line_at(const KL_SONG*s,unsigned t);
/* How much of syllable i is sung at time t, 0..256 (for the colour wipe). */
int kl_syl_progress(const KL_SONG*s,unsigned i,unsigned t);
/* Fast header-only read for the library list: title, artist, audio file name. */
int kl_header(const unsigned char*text,unsigned n,unsigned short*title,unsigned short*artist,unsigned short*audio,unsigned cap);
#endif
