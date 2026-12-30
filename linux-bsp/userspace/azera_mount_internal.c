/*
 * azera_mount_internal.c - Locate moviNAND DiskA2 (Part02) offset inside /dev/mmcblk0
 *
 * Hyundai Azera HG moviNAND hides a 64 MiB - 1 KiB (0x1FFFE sectors = 67,107,840 B)
 * firmware prefix ahead of the WinCE MBR. Part00 = DiskA, Part01 = DiskA3,
 * Part02 = DiskA2 (~6-7 GB factory map drive).
 *
 * Prints the exact byte offset of Part02 (DiskA2) on stdout so /init can run:
 *   mount -o loop,offset=<bytes> /dev/mmcblk0 /mnt/internal
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define MOVINAND_MBR_OFFSET (0x1FFFEULL * 512ULL) /* 67,107,840 bytes */

static uint32_t rd_le32(const uint8_t *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
	       ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

int main(int argc, char **argv)
{
	const char *dev = (argc > 1) ? argv[1] : "/dev/mmcblk0";
	uint8_t mbr[512];
	int fd = open(dev, O_RDONLY);
	if (fd < 0)
		return 1;
	if (pread(fd, mbr, sizeof(mbr), (off_t)MOVINAND_MBR_OFFSET) != (ssize_t)sizeof(mbr)) {
		close(fd);
		return 2;
	}
	close(fd);

	if (mbr[510] != 0x55 || mbr[511] != 0xAA)
		return 3;

	/* Inspect all 4 MBR primary entries; Part02 is entry[2] (largest map partition > 512 MiB) */
	uint64_t best_off = 0;
	uint32_t best_sectors = 0;
	int i;

	for (i = 0; i < 4; i++) {
		const uint8_t *e = &mbr[446 + i * 16];
		uint8_t ptype = e[4];
		uint32_t lba = rd_le32(e + 8);
		uint32_t nsec = rd_le32(e + 12);
		if (ptype == 0 || lba == 0 || nsec == 0)
			continue;
		/* Explicitly prefer entry 2 (Part02 = DiskA2) if it is >= 512 MiB (1,048,576 sectors) */
		if (i == 2 && nsec >= 1048576U) {
			best_off = MOVINAND_MBR_OFFSET + (uint64_t)lba * 512ULL;
			best_sectors = nsec;
			break;
		}
		/* Safety fallback: only ever pick a partition >= 2 GiB (never DiskA or DiskA3!) */
		if (i >= 2 && nsec >= 4194304U && nsec > best_sectors) {
			best_off = MOVINAND_MBR_OFFSET + (uint64_t)lba * 512ULL;
			best_sectors = nsec;
		}
	}

	if (best_off == 0)
		return 4;

	printf("%llu\n", (unsigned long long)best_off);
	return 0;
}
