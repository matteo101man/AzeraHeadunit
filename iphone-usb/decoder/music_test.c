/* CE harness for AzeraMusic.exe: plays \DiskA3\01 Test One.mp3 through the same
 * control block G Market uses, keeps the viewer heartbeat for 40 s (pressing
 * Next at 20 s), then QUIT. Results: \DiskA3\GMarket\AzeraMusic.log and
 * \DiskA3\music-test.txt. */
#include "../../usb-sky-menu/source-replacement/runtime/music-shared.h"
typedef void *HANDLE;typedef unsigned DWORD;typedef unsigned short WC;
#define W(s) ((const WC *)u##s)
extern HANDLE CreateFileMappingW(HANDLE, void *, DWORD, DWORD, DWORD, const WC *);
extern void *MapViewOfFile(HANDLE, DWORD, DWORD, DWORD, DWORD);
extern int CreateProcessW(const WC *, WC *, void *, void *, int, DWORD, void *, const WC *, void *, void *);
extern DWORD GetTickCount(void);
extern void Sleep(DWORD);
extern void ExitThread(DWORD);
extern HANDLE CreateFileW(const WC *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
extern int WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
extern int CloseHandle(HANDLE);
extern DWORD SetFilePointer(HANDLE, int, int *, DWORD);

volatile int music_test_runs = 1; /* keeps a .data section for ce_build.py */
static void out(const char *s) { music_test_runs++; DWORD n = 0, len = 0; HANDLE f = CreateFileW(W("\\DiskA3\\music-test.txt"), 0x40000000u, 1, 0, 4, 0x80, 0);
    if (f == (HANDLE)0xffffffffu) return; SetFilePointer(f, 0, 0, 2); while (s[len]) len++; WriteFile(f, s, len, &n, 0); WriteFile(f, "\r\n", 2, &n, 0); CloseHandle(f); }
static void num(char *o, const char *label, unsigned v) { char t[12]; int n = 0; while (*label) *o++ = *label++; do t[n++] = (char)('0' + v % 10); while (v /= 10); while (n) *o++ = t[--n]; *o = 0; }
void CollectorEntry(void) {
    HANDLE m = CreateFileMappingW((HANDLE)0xffffffffu, 0, 4, 0, sizeof(GM_MUSIC_SHARED), W("AzeraMusic.Control.v1"));
    GM_MUSIC_SHARED *c = m ? (GM_MUSIC_SHARED *)MapViewOfFile(m, 2, 0, 0, sizeof(GM_MUSIC_SHARED)) : 0; DWORD pi[4] = {0, 0, 0, 0}, start, i; char line[64];
    const WC *song = W("\\DiskA3\\01 Test One.mp3");
    if (!c) { out("no map"); ExitThread(1); }
    for (i = 0; song[i]; i++) c->path[i] = song[i]; c->path[i] = 0;
    c->viewer = GetTickCount() | 1; c->command = GM_MUSIC_CMD_PLAY; c->command_seq++;
    if (!CreateProcessW(W("\\DiskA3\\GMarket\\AzeraMusic.exe"), 0, 0, 0, 0, 0, 0, 0, 0, pi)) { out("launch failed"); ExitThread(2); }
    out("launched"); start = GetTickCount();
    while (GetTickCount() - start < 40000) {
        c->viewer = GetTickCount() | 1;
        if (GetTickCount() - start > 20000 && GetTickCount() - start < 20200) { c->command = GM_MUSIC_CMD_NEXT; c->command_seq++; out("next"); Sleep(250); }
        if (!((GetTickCount() - start) % 2000 < 100)) { Sleep(100); continue; }
        num(line, "state ", c->state); out(line); num(line, "  pos ms ", c->position_ms); out(line); num(line, "  track ", c->track); out(line); num(line, "  error ", c->error); out(line);
        Sleep(150);
    }
    c->command = GM_MUSIC_CMD_QUIT; c->command_seq++; c->viewer = 0; out("quit"); ExitThread(0);
}
