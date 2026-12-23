/* Minimal C runtime glue so FFmpeg (compiled against Zig's musl headers) links
 * against Windows CE's coredll.dll. coredll already exports malloc/free/memcpy/
 * strings/qsort/_vsnprintf and the double-precision math; this file supplies
 * the rest. Nothing here touches files, threads or the network.
 * Calling convention: soft-float ABI (doubles in core registers), as coredll. */
typedef unsigned int size_t_;
typedef __builtin_va_list va_list_;
/* ---- coredll imports (resolved by ce_build.py) ---- */
extern void *malloc(unsigned);
extern void free(void *);
extern void *realloc(void *, unsigned);
extern int _vsnprintf(char *, unsigned, const char *, va_list_);
extern double floor(double);
extern double ceil(double);
extern double pow(double, double);
extern double log(double);
extern double exp(double);
extern double sqrt(double);
extern double fmod(double, double);
extern double fabs(double);
extern double atan(double);
extern long strtol(const char *, char **, int);
extern unsigned long strtoul(const char *, char **, int);
extern unsigned GetTickCount(void);
extern void OutputDebugStringW(const unsigned short *);
extern void RaiseException(unsigned, unsigned, unsigned, const unsigned *);

/* ---- errno ---- */
static int ce_errno;
int *__errno_location(void) { return &ce_errno; }

/* ---- formatted output: C99 semantics on top of CE's _vsnprintf ---- */
int vsnprintf(char *buf, unsigned n, const char *fmt, va_list_ ap) {
    int r;
    if (!n) { char tmp[512]; r = _vsnprintf(tmp, sizeof tmp, fmt, ap); return r < 0 ? (int)sizeof tmp : r; }
    r = _vsnprintf(buf, n, fmt, ap);
    if (r < 0 || (unsigned)r >= n) { buf[n - 1] = 0; return r < 0 ? (int)n : r; }
    return r;
}
int snprintf(char *buf, unsigned n, const char *fmt, ...) {
    va_list_ ap; int r; __builtin_va_start(ap, fmt); r = vsnprintf(buf, n, fmt, ap); __builtin_va_end(ap); return r;
}
/* FFmpeg's default log callback writes to stderr; route the text to the CE debugger. */
typedef struct _FILE_ FILE_;
FILE_ *stderr = 0, *stdout = 0;
int vfprintf(FILE_ *f, const char *fmt, va_list_ ap) {
    char b[256]; unsigned short w[256]; int i, n; (void)f; n = vsnprintf(b, sizeof b, fmt, ap);
    for (i = 0; i < 255 && b[i]; i++) w[i] = (unsigned char)b[i]; w[i] = 0; OutputDebugStringW(w); return n;
}
int fprintf(FILE_ *f, const char *fmt, ...) { va_list_ ap; int r; __builtin_va_start(ap, fmt); r = vfprintf(f, fmt, ap); __builtin_va_end(ap); return r; }
int fputs(const char *s, FILE_ *f) { return fprintf(f, "%s", s); }
int fflush(FILE_ *f) { (void)f; return 0; }

/* ---- aligned allocation (NEON paths want 16..64-byte alignment) ---- */
int posix_memalign(void **out, unsigned align, unsigned size) {
    unsigned char *raw, *p; if (align < sizeof(void *)) align = sizeof(void *);
    raw = malloc(size + align + sizeof(void *)); if (!raw) return 12; /* ENOMEM */
    p = (unsigned char *)(((unsigned)(raw + sizeof(void *)) + align - 1) & ~(align - 1));
    ((void **)p)[-1] = raw; *out = p; return 0;
}
/* FFmpeg is configured with HAVE_ALIGNED_MALLOC (config.h patched), so av_malloc /
 * av_realloc / av_free use this trio. The raw block pointer and the requested size
 * sit just below the aligned pointer. */
void *_aligned_malloc(unsigned size, unsigned align) {
    unsigned char *raw, *p; if (align < 8) align = 8;
    raw = malloc(size + align + 2 * sizeof(void *)); if (!raw) return 0;
    p = (unsigned char *)(((unsigned)(raw + 2 * sizeof(void *)) + align - 1) & ~(align - 1));
    ((void **)p)[-1] = raw; ((unsigned *)p)[-2] = size; return p;
}
void _aligned_free(void *p) { if (p) free(((void **)p)[-1]); }
void *_aligned_realloc(void *p, unsigned size, unsigned align) {
    unsigned char *n; unsigned old, i;
    if (!p) return _aligned_malloc(size, align);
    n = _aligned_malloc(size, align); if (!n) return 0;
    old = ((unsigned *)p)[-2]; if (old > size) old = size;
    for (i = 0; i < old; i++) n[i] = ((unsigned char *)p)[i];
    _aligned_free(p); return n;
}

/* ---- small libc pieces coredll lacks ---- */
long long strtoll(const char *s, char **e, int b) { return strtol(s, e, b); }
unsigned long long strtoull(const char *s, char **e, int b) { return strtoul(s, e, b); }
char *getenv(const char *n) { (void)n; return 0; }
long time(long *t) { long v = (long)(GetTickCount() / 1000u); if (t) *t = v; return v; }
long clock(void) { return (long)GetTickCount(); }
char *strerror(int e) { (void)e; return (char *)"error"; }
int isdigit(int c) { return c >= '0' && c <= '9'; }
int isspace(int c) { return c == ' ' || (c >= 9 && c <= 13); }
int isalpha(int c) { return (c | 32) >= 'a' && (c | 32) <= 'z'; }
int isalnum(int c) { return isdigit(c) || isalpha(c); }
int isxdigit(int c) { return isdigit(c) || ((c | 32) >= 'a' && (c | 32) <= 'f'); }
void *bsearch(const void *key, const void *base, unsigned n, unsigned size, int (*cmp)(const void *, const void *)) {
    const unsigned char *b = base; while (n) { unsigned h = n / 2; int c = cmp(key, b + h * size);
        if (!c) return (void *)(b + h * size); if (c > 0) { b += (h + 1) * size; n -= h + 1; } else n = h; } return 0;
}
void abort(void) { RaiseException(0xE0000001u, 1, 0, 0); for (;;) {} }

/* ---- float / C99 math built on coredll's double functions ---- */
float powf(float a, float b) { return (float)pow(a, b); }
float logf(float a) { return (float)log(a); }
float expf(float a) { return (float)exp(a); }
double log2(double a) { return log(a) * 1.4426950408889634; }
float log2f(float a) { return (float)log2(a); }
double exp2(double a) { return pow(2.0, a); }
float exp2f(float a) { return (float)pow(2.0, a); }
double trunc(double a) { return a < 0 ? ceil(a) : floor(a); }
float truncf(float a) { return (float)trunc(a); }
double round(double a) { return a < 0 ? ceil(a - 0.5) : floor(a + 0.5); }
float roundf(float a) { return (float)round(a); }
double rint(double a) { double f = floor(a), d = a - f; if (d > 0.5 || (d == 0.5 && fmod(f, 2.0) != 0)) f += 1.0; return f; }
long lrint(double a) { return (long)rint(a); }
long lrintf(float a) { return (long)rint(a); }
long long llrint(double a) { return (long long)rint(a); }
double cbrt(double a) { return a < 0 ? -pow(-a, 1.0 / 3.0) : pow(a, 1.0 / 3.0); }
double hypot(double a, double b) { return sqrt(a * a + b * b); }
float sqrtf_(float a) { return (float)sqrt(a); }
float fabsf(float a) { return a < 0 ? -a : a; }
float floorf_(float a) { return (float)floor(a); }
double fmin(double a, double b) { return a < b ? a : b; }
double fmax(double a, double b) { return a > b ? a : b; }
float fminf(float a, float b) { return a < b ? a : b; }
float fmaxf(float a, float b) { return a > b ? a : b; }
double atan2_(double y, double x) { (void)y; return atan(x); }

/* ---- POSIX / musl pieces the H.264 decoder links but never needs on CE ---- */
extern double ldexp(double, int);
extern void Sleep(unsigned);
int open(const char *p, int f, ...) { (void)p; (void)f; ce_errno = 2; return -1; }
int fcntl(int fd, int cmd, ...) { (void)fd; (void)cmd; return -1; }
void *fdopen(int fd, const char *m) { (void)fd; (void)m; return 0; }
int isatty(int fd) { (void)fd; return 0; }
int mkstemp(char *t) { (void)t; return -1; }
unsigned long getauxval(unsigned long t) { (void)t; return 0; }   /* CPU features come from config (NEON on) */
int sched_getaffinity(int pid, unsigned size, void *set) { (void)pid; (void)size; (void)set; return -1; }
int __sched_cpucount(unsigned size, const void *set) { (void)size; (void)set; return 1; }
int strerror_r(int e, char *buf, unsigned n) { const char *m = "error"; unsigned i; (void)e; for (i = 0; i + 1 < n && m[i]; i++) buf[i] = m[i]; if (n) buf[i] = 0; return 0; }
unsigned strftime(char *s, unsigned n, const char *f, const void *tm) { (void)f; (void)tm; if (n) s[0] = 0; return 0; }
float rintf(float a) { return (float)rint(a); }
double scalbn(double x, int n) { return ldexp(x, n); }
/* musl's time64 entry points (32-bit ARM musl uses 64-bit time_t). */
struct ce_ts64 { long long sec; long nsec; };
struct ce_tv64 { long long sec; long usec; };
int __clock_gettime64(int clk, struct ce_ts64 *ts) { unsigned t = GetTickCount(); (void)clk; ts->sec = t / 1000u; ts->nsec = (long)(t % 1000u) * 1000000L; return 0; }
int __gettimeofday_time64(struct ce_tv64 *tv, void *tz) { unsigned t = GetTickCount(); (void)tz; if (tv) { tv->sec = t / 1000u; tv->usec = (long)(t % 1000u) * 1000L; } return 0; }
int __nanosleep_time64(const struct ce_ts64 *req, struct ce_ts64 *rem) { (void)rem; Sleep((unsigned)(req->sec * 1000 + req->nsec / 1000000L)); return 0; }
static int ce_tm[11];
void *__gmtime64_r(const long long *t, void *out) { int i; (void)t; for (i = 0; i < 11; i++) ((int *)out)[i] = 0; return out; }
void *__localtime64_r(const long long *t, void *out) { return __gmtime64_r(t, out); }
long long __mktime64(void *tm) { (void)tm; return 0; }
/* musl's isnan/isinf/isfinite macros call __fpclassify (FP_NAN 0, FP_INFINITE 1,
 * FP_ZERO 2, FP_SUBNORMAL 3, FP_NORMAL 4). Pure bit test, no FPU state. */
int __fpclassify(double x) { union { double d; unsigned long long u; } v; unsigned e; v.d = x; e = (unsigned)(v.u >> 52) & 0x7ff;
    if (e == 0x7ff) return (v.u << 12) ? 0 : 1; if (!e) return (v.u << 1) ? 3 : 2; return 4; }
int __fpclassifyf(float x) { union { float f; unsigned u; } v; unsigned e; v.f = x; e = (v.u >> 23) & 0xff;
    if (e == 0xff) return (v.u << 9) ? 0 : 1; if (!e) return (v.u << 1) ? 3 : 2; return 4; }
int mkdir(const char *p, unsigned m) { (void)p; (void)m; ce_errno = 1; return -1; }   /* FFmpeg never creates folders here */
/* float variants used by the audio decoders (AAC/USAC, TX transforms) */
extern double atan2(double, double);
float atan2f(float y, float x) { return (float)atan2(y, x); }
float atanf(float a) { return (float)atan(a); }
float cbrtf(float a) { return (float)cbrt(a); }
long long llrintf(float a) { return (long long)rint(a); }

/* ---- no NEON from the toolchain runtime (ce_build --vfp-c builds) ----
 * Zig's compiler_rt emits NEON in its int64->double helpers even for a CPU
 * without NEON; the car's CE kernel kills a process on a NEON instruction that
 * is the first FP instruction after a thread switch (0xC000001D). coredll's
 * own __i64tod/__u64tod do the same conversion with VFP only. memcpy/memset/
 * memmove/tan/log10 are bound to coredll through --extra-imports. */
#ifdef AZERA_CE_VFP_ONLY
extern double __i64tod(long long);
extern double __u64tod(unsigned long long);
double __aeabi_l2d(long long x) { return __i64tod(x); }
double __aeabi_ul2d(unsigned long long x) { return __u64tod(x); }
/* zig's sin/cos/sinf/cosf use compiler_rt rem_pio2_large, which has NEON: coredll's instead */
extern double sin(double);
extern double cos(double);
float sinf(float x) { return (float)sin(x); }
float cosf(float x) { return (float)cos(x); }
#endif
