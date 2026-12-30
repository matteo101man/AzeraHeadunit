// SPDX-License-Identifier: GPL-2.0-only
/*
 * azera-boot-ok — Zero-Brick A/B Boot Confirmation & Target Switcher
 * for 2013 Hyundai Azera HG (TI OMAP3530 moviNAND).
 *
 * Updates BOTH primary (0x160000, sec 0x0B00) and mirror (0x161000, sec 0x0B08)
 * AZBC sectors defined in native-firmware/docs/azera_flash_layout.h.
 */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../../native-firmware/docs/azera_flash_layout.h"

_Static_assert(sizeof(azera_azbc_t) == 512, "azera_azbc_t must be 512 bytes");
_Static_assert(sizeof(azera_azln_t) == 512, "azera_azln_t must be 512 bytes");

#define AZBC_PRIMARY_OFF ((off_t)AZERA_SEC_AZBC_PRIMARY * AZERA_SECTOR_SIZE)
#define AZBC_MIRROR_OFF  ((off_t)AZERA_SEC_AZBC_MIRROR  * AZERA_SECTOR_SIZE)

static uint32_t ieee_crc32(const void *data, size_t len)
{
	const uint8_t *p = (const uint8_t *)data;
	uint32_t crc = 0xFFFFFFFFU;
	size_t i;
	int b;

	for (i = 0; i < len; i++) {
		crc ^= (uint32_t)p[i];
		for (b = 0; b < 8; b++) {
			if (crc & 1U)
				crc = (crc >> 1) ^ 0xEDB88320U;
			else
				crc >>= 1;
		}
	}
	return crc ^ 0xFFFFFFFFU;
}

static bool azbc_is_valid(const azera_azbc_t *r)
{
	uint32_t calc;

	if (r->magic != AZBC_MAGIC)
		return false;
	if (r->version != AZBC_VERSION)
		return false;
	if (r->magic_tail != ~AZBC_MAGIC)
		return false;

	calc = ieee_crc32(r, offsetof(azera_azbc_t, crc32_fields));
	return calc == r->crc32_fields;
}

static void azbc_seal(azera_azbc_t *r)
{
	r->magic = AZBC_MAGIC;
	r->version = AZBC_VERSION;
	r->crc32_fields = ieee_crc32(r, offsetof(azera_azbc_t, crc32_fields));
	r->magic_tail = ~AZBC_MAGIC;
}

static const char *target_name(uint32_t t)
{
	switch (t) {
	case AZERA_TARGET_WINCE:        return "wince";
	case AZERA_TARGET_LINUX_A:      return "linux-a";
	case AZERA_TARGET_LINUX_B:      return "linux-b";
	case AZERA_TARGET_GOLDEN_EBOOT: return "eboot";
	case AZERA_TARGET_FULL_UBOOT:   return "uboot";
	default:                        return "unknown";
	}
}

static int parse_target(const char *s, uint32_t *out)
{
	if (strcmp(s, "wince") == 0) {
		*out = AZERA_TARGET_WINCE;
		return 0;
	}
	if (strcmp(s, "linux-a") == 0) {
		*out = AZERA_TARGET_LINUX_A;
		return 0;
	}
	if (strcmp(s, "linux-b") == 0) {
		*out = AZERA_TARGET_LINUX_B;
		return 0;
	}
	if (strcmp(s, "eboot") == 0 || strcmp(s, "golden-eboot") == 0) {
		*out = AZERA_TARGET_GOLDEN_EBOOT;
		return 0;
	}
	if (strcmp(s, "uboot") == 0 || strcmp(s, "full-uboot") == 0) {
		*out = AZERA_TARGET_FULL_UBOOT;
		return 0;
	}
	return -1;
}

static int pread_full(int fd, void *buf, size_t len, off_t off)
{
	uint8_t *p = (uint8_t *)buf;
	size_t done = 0;

	while (done < len) {
		ssize_t n = pread(fd, p + done, len - done, off + (off_t)done);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			return -errno;
		}
		if (n == 0)
			return -EIO;
		done += (size_t)n;
	}
	return 0;
}

static int pwrite_full(int fd, const void *buf, size_t len, off_t off)
{
	const uint8_t *p = (const uint8_t *)buf;
	size_t done = 0;

	while (done < len) {
		ssize_t n = pwrite(fd, p + done, len - done, off + (off_t)done);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			return -errno;
		}
		done += (size_t)n;
	}
	return 0;
}

static int load_best_azbc(int fd, azera_azbc_t *out, bool *pri_ok, bool *mir_ok)
{
	azera_azbc_t pri, mir;
	int r1, r2;

	memset(&pri, 0, sizeof(pri));
	memset(&mir, 0, sizeof(mir));

	r1 = pread_full(fd, &pri, sizeof(pri), AZBC_PRIMARY_OFF);
	r2 = pread_full(fd, &mir, sizeof(mir), AZBC_MIRROR_OFF);

	*pri_ok = (r1 == 0) && azbc_is_valid(&pri);
	*mir_ok = (r2 == 0) && azbc_is_valid(&mir);

	if (*pri_ok && *mir_ok) {
		*out = (pri.seq >= mir.seq) ? pri : mir;
		return 0;
	}
	if (*pri_ok) {
		*out = pri;
		return 0;
	}
	if (*mir_ok) {
		*out = mir;
		return 0;
	}
	return -ENOENT;
}

static int write_both_azbc(int fd, azera_azbc_t *rec)
{
	int r;

	azbc_seal(rec);

	r = pwrite_full(fd, rec, sizeof(*rec), AZBC_PRIMARY_OFF);
	if (r < 0)
		return r;
	r = pwrite_full(fd, rec, sizeof(*rec), AZBC_MIRROR_OFF);
	if (r < 0)
		return r;
	if (fsync(fd) < 0 && errno != EINVAL)
		return -errno;
	return 0;
}

static void print_azbc(const char *tag, const azera_azbc_t *r, bool valid)
{
	if (!valid) {
		printf("%s: INVALID (magic=0x%08X ver=%u tail=0x%08X)\n",
		       tag, r->magic, r->version, r->magic_tail);
		return;
	}
	printf("%s: VALID seq=%u target=%u(%s) fallback=%u(%s) bootcount=%u/%u flags=0x%08X crc=0x%08X\n",
	       tag, r->seq, r->boot_target, target_name(r->boot_target),
	       r->fallback_target, target_name(r->fallback_target),
	       r->bootcount, r->bootlimit, r->flags, r->crc32_fields);
}

static int run_confirm(const char *devpath, bool init_if_empty)
{
	azera_azbc_t rec;
	bool pri_ok = false, mir_ok = false;
	int fd, ret;

	fd = open(devpath, O_RDWR);
	if (fd < 0) {
		fprintf(stderr, "azera-boot-ok: cannot open %s: %s\n",
			devpath, strerror(errno));
		return 1;
	}

	ret = load_best_azbc(fd, &rec, &pri_ok, &mir_ok);
	if (ret < 0) {
		if (!init_if_empty) {
			fprintf(stderr,
				"azera-boot-ok: no valid AZBC found on %s (skipping write)\n",
				devpath);
			close(fd);
			return 2;
		}
		memset(&rec, 0, sizeof(rec));
		rec.boot_target = AZERA_TARGET_LINUX_A;
		rec.fallback_target = AZERA_TARGET_WINCE;
		rec.bootlimit = AZBC_DEFAULT_BOOTLIMIT;
		rec.flags = AZBC_FLAG_LINUX_A_VALID | AZBC_FLAG_FALLBACK_WINCE;
	}

	rec.bootcount = 0;
	rec.flags |= AZBC_FLAG_BOOT_CONFIRMED;
	rec.seq += 1U;

	ret = write_both_azbc(fd, &rec);
	close(fd);
	if (ret < 0) {
		fprintf(stderr, "azera-boot-ok: failed writing AZBC: %s\n",
			strerror(-ret));
		return 1;
	}

	printf("azera-boot-ok: confirmed healthy Linux boot on %s (seq=%u, target=%s, flags=0x%08X)\n",
	       devpath, rec.seq, target_name(rec.boot_target), rec.flags);
	return 0;
}

static int run_set_target(const char *devpath, const char *target_str)
{
	azera_azbc_t rec;
	bool pri_ok = false, mir_ok = false;
	uint32_t target = 0;
	int fd, ret;

	if (parse_target(target_str, &target) < 0) {
		fprintf(stderr,
			"azera-boot-ok: invalid target '%s' (use: wince|linux-a|linux-b|eboot|uboot)\n",
			target_str);
		return 1;
	}

	fd = open(devpath, O_RDWR);
	if (fd < 0) {
		fprintf(stderr, "azera-boot-ok: cannot open %s: %s\n",
			devpath, strerror(errno));
		return 1;
	}

	ret = load_best_azbc(fd, &rec, &pri_ok, &mir_ok);
	if (ret < 0) {
		fprintf(stderr, "azera-boot-ok: no valid AZBC found on %s\n", devpath);
		close(fd);
		return 2;
	}

	rec.boot_target = target;
	rec.bootcount = 0;
	rec.seq += 1U;

	ret = write_both_azbc(fd, &rec);
	close(fd);
	if (ret < 0) {
		fprintf(stderr, "azera-boot-ok: failed writing AZBC: %s\n",
			strerror(-ret));
		return 1;
	}

	printf("azera-boot-ok: set next boot target to %s (%u) on %s (seq=%u)\n",
	       target_name(target), target, devpath, rec.seq);
	return 0;
}

static int run_status(const char *devpath)
{
	azera_azbc_t pri, mir;
	int fd;

	fd = open(devpath, O_RDONLY);
	if (fd < 0) {
		fprintf(stderr, "azera-boot-ok: cannot open %s: %s\n",
			devpath, strerror(errno));
		return 1;
	}

	memset(&pri, 0, sizeof(pri));
	memset(&mir, 0, sizeof(mir));
	(void)pread_full(fd, &pri, sizeof(pri), AZBC_PRIMARY_OFF);
	(void)pread_full(fd, &mir, sizeof(mir), AZBC_MIRROR_OFF);
	close(fd);

	print_azbc("PRIMARY(0x160000)", &pri, azbc_is_valid(&pri));
	print_azbc("MIRROR (0x161000)", &mir, azbc_is_valid(&mir));
	return 0;
}

static int run_self_test(void)
{
	const char *img = "/tmp/azbc-selftest.img";
	azera_azbc_t seed, pri, mir;
	int fd;

	unlink(img);
	fd = open(img, O_RDWR | O_CREAT | O_TRUNC, 0600);
	if (fd < 0) {
		fprintf(stderr, "AZERA_BOOT_OK_SELFTEST: FAIL (create: %s)\n", strerror(errno));
		return 1;
	}
	if (ftruncate(fd, 0x200000) < 0) {
		fprintf(stderr, "AZERA_BOOT_OK_SELFTEST: FAIL (truncate: %s)\n", strerror(errno));
		close(fd);
		unlink(img);
		return 1;
	}

	/* Seed primary with seq=5, bootcount=2 (unconfirmed Linux A attempt), corrupt mirror */
	memset(&seed, 0, sizeof(seed));
	seed.seq = 5;
	seed.boot_target = AZERA_TARGET_LINUX_A;
	seed.fallback_target = AZERA_TARGET_WINCE;
	seed.bootcount = 2;
	seed.bootlimit = AZBC_DEFAULT_BOOTLIMIT;
	seed.flags = AZBC_FLAG_GOLDEN_VALID | AZBC_FLAG_LINUX_A_VALID | AZBC_FLAG_FALLBACK_WINCE;
	azbc_seal(&seed);

	if (pwrite_full(fd, &seed, sizeof(seed), AZBC_PRIMARY_OFF) < 0) {
		close(fd);
		unlink(img);
		return 1;
	}
	memset(&mir, 0xA5, sizeof(mir));
	if (pwrite_full(fd, &mir, sizeof(mir), AZBC_MIRROR_OFF) < 0) {
		close(fd);
		unlink(img);
		return 1;
	}
	close(fd);

	/* 1. Run confirm -> must heal mirror, seq=6, bootcount=0, BOOT_CONFIRMED=1 */
	if (run_confirm(img, false) != 0) {
		unlink(img);
		return 1;
	}

	fd = open(img, O_RDONLY);
	if (fd < 0 ||
	    pread_full(fd, &pri, sizeof(pri), AZBC_PRIMARY_OFF) < 0 ||
	    pread_full(fd, &mir, sizeof(mir), AZBC_MIRROR_OFF) < 0) {
		if (fd >= 0)
			close(fd);
		unlink(img);
		return 1;
	}
	close(fd);

	if (!azbc_is_valid(&pri) || !azbc_is_valid(&mir) ||
	    memcmp(&pri, &mir, sizeof(pri)) != 0 ||
	    pri.seq != 6 || pri.bootcount != 0 ||
	    !(pri.flags & AZBC_FLAG_BOOT_CONFIRMED)) {
		fprintf(stderr, "AZERA_BOOT_OK_SELFTEST: FAIL (confirm verification mismatch)\n");
		unlink(img);
		return 1;
	}

	/* 2. Switch target to WinCE -> seq=7, target=WINCE */
	if (run_set_target(img, "wince") != 0) {
		unlink(img);
		return 1;
	}

	fd = open(img, O_RDONLY);
	if (fd < 0 ||
	    pread_full(fd, &pri, sizeof(pri), AZBC_PRIMARY_OFF) < 0 ||
	    pread_full(fd, &mir, sizeof(mir), AZBC_MIRROR_OFF) < 0) {
		if (fd >= 0)
			close(fd);
		unlink(img);
		return 1;
	}
	close(fd);

	if (!azbc_is_valid(&pri) || !azbc_is_valid(&mir) ||
	    memcmp(&pri, &mir, sizeof(pri)) != 0 ||
	    pri.seq != 7 || pri.boot_target != AZERA_TARGET_WINCE ||
	    pri.bootcount != 0) {
		fprintf(stderr, "AZERA_BOOT_OK_SELFTEST: FAIL (set-target verification mismatch)\n");
		unlink(img);
		return 1;
	}

	/* 3. Switch target to Golden Stock EBOOT -> seq=8, target=GOLDEN_EBOOT */
	if (run_set_target(img, "eboot") != 0) {
		unlink(img);
		return 1;
	}

	fd = open(img, O_RDONLY);
	if (fd < 0 ||
	    pread_full(fd, &pri, sizeof(pri), AZBC_PRIMARY_OFF) < 0) {
		if (fd >= 0)
			close(fd);
		unlink(img);
		return 1;
	}
	close(fd);
	unlink(img);

	if (!azbc_is_valid(&pri) || pri.seq != 8 ||
	    pri.boot_target != AZERA_TARGET_GOLDEN_EBOOT) {
		fprintf(stderr, "AZERA_BOOT_OK_SELFTEST: FAIL (eboot target mismatch)\n");
		return 1;
	}

	printf("AZERA_BOOT_OK_SELFTEST: PASS (struct=512B, CRC32+mirror-heal+confirm+wince+eboot verified)\n");
	return 0;
}

static void usage(void)
{
	printf("Usage: azera-boot-ok [OPTIONS]\n"
	       "  --device <path>         Block device or image (default: /dev/mmcblk0)\n"
	       "  --confirm               Clear bootcount, set BOOT_CONFIRMED (default)\n"
	       "  --set-target <target>   Set boot target: wince | linux-a | linux-b | eboot | uboot\n"
	       "  --status                Display Primary & Mirror AZBC sectors\n"
	       "  --self-test             Run end-to-end AZBC CRC32 & mirror-healing self-test\n");
}

int main(int argc, char **argv)
{
	const char *devpath = "/dev/mmcblk0";
	const char *set_target = NULL;
	bool do_status = false;
	bool do_selftest = false;
	bool init_if_empty = false;
	int i;

	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--device") == 0 && i + 1 < argc) {
			devpath = argv[++i];
		} else if (strcmp(argv[i], "--set-target") == 0 && i + 1 < argc) {
			set_target = argv[++i];
		} else if (strcmp(argv[i], "--status") == 0) {
			do_status = true;
		} else if (strcmp(argv[i], "--confirm") == 0) {
			/* default */
		} else if (strcmp(argv[i], "--init-if-empty") == 0) {
			init_if_empty = true;
		} else if (strcmp(argv[i], "--self-test") == 0) {
			do_selftest = true;
		} else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
			usage();
			return 0;
		} else {
			fprintf(stderr, "azera-boot-ok: unknown option '%s'\n", argv[i]);
			usage();
			return 1;
		}
	}

	if (do_selftest)
		return run_self_test();
	if (do_status)
		return run_status(devpath);
	if (set_target)
		return run_set_target(devpath, set_target);
	return run_confirm(devpath, init_if_empty);
}
