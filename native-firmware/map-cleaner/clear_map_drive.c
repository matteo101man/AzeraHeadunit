/*
 * AzeraClearMapDrive.exe - Safe Internal Map Drive (\DiskA2 / Part02) Cleaner
 *                          for 2013 Hyundai Azera HG (OMAP3530, WinCE 6.0)
 *
 * Strictly operates ONLY on \DiskA2 (DSK1: Part02, the ~6-7 GB factory 2013
 * NA_LE.haf* map partition). NEVER touches \DiskA (Part00) or \DiskA3 (Part01).
 *
 * Steps:
 *  1. Verifies \DiskA2 exists and queries current total/free MB.
 *  2. Prompts user via MessageBoxW (unless /yes is passed on command line).
 *  3. Clears PARTITION_ATTRIBUTE_READONLY on DSK1: Part02 if set by stock AutoStartUp.
 *  4. Recursively removes \DiskA2\MAP (clearing read-only attributes on map files).
 *  5. Creates clean user directories on \DiskA2: Maps, Music, Karaoke, Decades, PS1.
 *  6. Reports reclaimed free space in MB and logs to \DiskB\AzeraClearMapDrive.log.
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
typedef unsigned int U32;
typedef int I32;
typedef unsigned short W;
typedef void *H;
typedef unsigned long long U64;

#define INVALID_H ((H)(U32)0xFFFFFFFFu)
#define INVALID_ATTR 0xFFFFFFFFu
#define ATTR_DIR 0x10u
#define ATTR_NORMAL 0x80u
#define MB_OK 0x00u
#define MB_YESNO 0x04u
#define MB_ICONWARN 0x30u
#define MB_ICONINFO 0x40u
#define IDYES 6

typedef struct {
	U32 attr;
	U32 ctime[2], atime[2], wtime[2];
	U32 size_hi, size_lo;
	U32 res0, res1;
	W name[260];
} FIND_DATA;

typedef struct {
	U32 cbSize;
	W szPartitionName[32];
	W szFileSys[32];
	W szVolumeName[32];
	U64 snNumSectors;
	U32 ftCreated[2];
	U32 ftLastModified[2];
	U32 dwAttributes;
	unsigned char bPartType;
	unsigned char pad[3];
} PARTINFO_CE;

extern void ExitThread(U32);
extern W *GetCommandLineW(void);
extern I32 MessageBoxW(H, const W *, const W *, U32);
extern U32 GetFileAttributesW(const W *);
extern I32 SetFileAttributesW(const W *, U32);
extern I32 DeleteFileW(const W *);
extern I32 RemoveDirectoryW(const W *);
extern I32 CreateDirectoryW(const W *, void *);
extern H FindFirstFileW(const W *, FIND_DATA *);
extern I32 FindNextFileW(H, FIND_DATA *);
extern I32 FindClose(H);
extern I32 GetDiskFreeSpaceExW(const W *, U64 *, U64 *, U64 *);
extern H OpenStore(const W *);
extern H OpenPartition(H, const W *);
extern I32 GetPartitionInfo(H, void *);
extern I32 SetPartitionAttributes(H, U32);
extern I32 CloseHandle(H);
extern H CreateFileW(const W *, U32, U32, void *, U32, U32, H);
extern I32 WriteFile(H, const void *, U32, U32 *, void *);
extern I32 FlushFileBuffers(H);

static U32 g_files_deleted;
static U32 g_dirs_deleted;
static U32 g_errors;

static void wzero(void *p, U32 n)
{
	unsigned char *b = (unsigned char *)p;
	while (n--) *b++ = 0;
}

static U32 wlen(const W *s)
{
	U32 n = 0;
	while (s && s[n]) n++;
	return n;
}

static W *wcat(W *dst, const W *src)
{
	while (*dst) dst++;
	while (*src) *dst++ = *src++;
	*dst = 0;
	return dst;
}

static W *wcat_u32(W *dst, U32 v)
{
	W tmp[12];
	U32 n = 0;
	while (*dst) dst++;
	do {
		tmp[n++] = (W)('0' + (v % 10u));
		v /= 10u;
	} while (v);
	while (n) *dst++ = tmp[--n];
	*dst = 0;
	return dst;
}

static I32 wcontains_yes(const W *cmd)
{
	U32 i;
	if (!cmd) return 0;
	for (i = 0; cmd[i]; i++) {
		if ((cmd[i] == '/' || cmd[i] == '-') &&
		    (cmd[i + 1] == 'y' || cmd[i + 1] == 'Y') &&
		    (cmd[i + 2] == 'e' || cmd[i + 2] == 'E') &&
		    (cmd[i + 3] == 's' || cmd[i + 3] == 'S'))
			return 1;
	}
	return 0;
}

static void unlock_part02_rw(void)
{
	H store = OpenStore(u"DSK1:");
	H part;
	PARTINFO_CE pi;

	if (!store || store == INVALID_H) return;
	part = OpenPartition(store, u"Part02");
	if (part && part != INVALID_H) {
		wzero(&pi, sizeof(pi));
		pi.cbSize = sizeof(pi);
		if (GetPartitionInfo(part, &pi)) {
			if (pi.dwAttributes & 0x2u) {
				SetPartitionAttributes(part, pi.dwAttributes & ~0x2u);
			}
		}
		CloseHandle(part);
	}
	CloseHandle(store);
}

static void delete_tree(const W *dir, int depth)
{
	W pat[280];
	W child[280];
	FIND_DATA fd;
	H h;
	U32 base_len;

	if (depth > 8) return;
	base_len = wlen(dir);
	if (base_len == 0 || base_len > 240) return;

	pat[0] = 0;
	wcat(pat, dir);
	wcat(pat, u"\\*");

	wzero(&fd, sizeof(fd));
	h = FindFirstFileW(pat, &fd);
	if (h && h != INVALID_H) {
		do {
			if (fd.name[0] == '.' &&
			    (fd.name[1] == 0 || (fd.name[1] == '.' && fd.name[2] == 0)))
				continue;
			if (base_len + 1 + wlen(fd.name) >= 275)
				continue;
			child[0] = 0;
			wcat(child, dir);
			wcat(child, u"\\");
			wcat(child, fd.name);

			if (fd.attr & ATTR_DIR) {
				delete_tree(child, depth + 1);
				SetFileAttributesW(child, ATTR_NORMAL);
				if (RemoveDirectoryW(child)) g_dirs_deleted++;
				else g_errors++;
			} else {
				SetFileAttributesW(child, ATTR_NORMAL);
				if (DeleteFileW(child)) g_files_deleted++;
				else g_errors++;
			}
		} while (FindNextFileW(h, &fd));
		FindClose(h);
	}
}

static void write_usb_log(U32 before_mb, U32 after_mb, U32 total_mb)
{
	char buf[256];
	U32 p = 0, wr = 0;
	H f;
	const char *s1 = "AzeraClearMapDrive: DiskA2 total_mb=";
	const char *s2 = " free_before_mb=";
	const char *s3 = " free_after_mb=";
	const char *s4 = " files_deleted=";
	const char *s5 = " errors=";
	U32 vals[5];
	const char *strs[5];
	int i;

	vals[0] = total_mb; vals[1] = before_mb; vals[2] = after_mb;
	vals[3] = g_files_deleted; vals[4] = g_errors;
	strs[0] = s1; strs[1] = s2; strs[2] = s3; strs[3] = s4; strs[4] = s5;

	for (i = 0; i < 5; i++) {
		const char *q = strs[i];
		char num[12];
		U32 n = 0, v = vals[i];
		while (*q && p < 240) buf[p++] = *q++;
		do { num[n++] = (char)('0' + (v % 10u)); v /= 10u; } while (v);
		while (n && p < 240) buf[p++] = num[--n];
	}
	buf[p++] = '\r'; buf[p++] = '\n';

	f = CreateFileW(u"\\DiskB\\AzeraClearMapDrive.log", 0x40000000u, 1u, 0, 2u, ATTR_NORMAL, 0);
	if (f && f != INVALID_H) {
		WriteFile(f, buf, p, &wr, 0);
		FlushFileBuffers(f);
		CloseHandle(f);
	}
}

void AzeraClearMapEntry(void)
{
	U64 avail = 0, total = 0, free_before = 0, free_after = 0;
	U32 total_mb = 0, before_mb = 0, after_mb = 0;
	W msg[512];
	I32 auto_yes = wcontains_yes(GetCommandLineW());

	if (GetFileAttributesW(u"\\DiskA2") == INVALID_ATTR) {
		MessageBoxW(0, u"\\DiskA2 was not found on this headunit.\r\nNothing was changed.",
			    u"Azera Clear Map Drive", MB_OK | MB_ICONWARN);
		ExitThread(1u);
		return;
	}

	if (GetDiskFreeSpaceExW(u"\\DiskA2", &avail, &total, &free_before)) {
		total_mb = (U32)(total >> 20);
		before_mb = (U32)(free_before >> 20);
	}

	if (!auto_yes) {
		msg[0] = 0;
		wcat(msg, u"Clear OEM 2013 factory maps on \\DiskA2 (Part02)?\r\n\r\n");
		wcat(msg, u"DiskA2 Total: "); wcat_u32(msg, total_mb); wcat(msg, u" MB\r\n");
		wcat(msg, u"DiskA2 Free now: "); wcat_u32(msg, before_mb); wcat(msg, u" MB\r\n\r\n");
		wcat(msg, u"Only \\DiskA2\\MAP will be deleted.\r\n");
		wcat(msg, u"\\DiskA (OS/Apps) and \\DiskA3 (GMarket) are NEVER touched.\r\n\r\n");
		wcat(msg, u"Tap YES to reclaim internal storage.");
		if (MessageBoxW(0, msg, u"Azera Clear Map Drive", MB_YESNO | MB_ICONWARN) != IDYES) {
			ExitThread(0u);
			return;
		}
	}

	unlock_part02_rw();

	if (GetFileAttributesW(u"\\DiskA2\\MAP") != INVALID_ATTR) {
		delete_tree(u"\\DiskA2\\MAP", 0);
		SetFileAttributesW(u"\\DiskA2\\MAP", ATTR_NORMAL);
		RemoveDirectoryW(u"\\DiskA2\\MAP");
	}

	CreateDirectoryW(u"\\DiskA2\\Maps", 0);
	CreateDirectoryW(u"\\DiskA2\\Music", 0);
	CreateDirectoryW(u"\\DiskA2\\Karaoke", 0);
	CreateDirectoryW(u"\\DiskA2\\Decades", 0);
	CreateDirectoryW(u"\\DiskA2\\PS1", 0);

	if (GetDiskFreeSpaceExW(u"\\DiskA2", &avail, &total, &free_after)) {
		after_mb = (U32)(free_after >> 20);
	}

	write_usb_log(before_mb, after_mb, total_mb);

	if (!auto_yes) {
		msg[0] = 0;
		wcat(msg, u"Internal Map Drive (\\DiskA2) cleared!\r\n\r\n");
		wcat(msg, u"Files deleted: "); wcat_u32(msg, g_files_deleted); wcat(msg, u"\r\n");
		wcat(msg, u"Errors: "); wcat_u32(msg, g_errors); wcat(msg, u"\r\n");
		wcat(msg, u"Free before: "); wcat_u32(msg, before_mb); wcat(msg, u" MB\r\n");
		wcat(msg, u"Free NOW: "); wcat_u32(msg, after_mb); wcat(msg, u" MB / "); wcat_u32(msg, total_mb); wcat(msg, u" MB\r\n\r\n");
		wcat(msg, u"Created clean folders: Maps, Music, Karaoke, Decades, PS1.");
		MessageBoxW(0, msg, u"Azera Clear Map Drive", MB_OK | MB_ICONINFO);
	}

	ExitThread(g_errors ? 2u : 0u);
}
