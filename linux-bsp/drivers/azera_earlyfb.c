// SPDX-License-Identifier: GPL-2.0-only
/*
 * azera_earlyfb.c — Paging-Init-Safe Scrolling Early Framebuffer Console (earlycon=azerafb)
 * + Dual Persistent SDRAM Crash Logger ("AZLG" @ 0x84200000 & 0x8F800000)
 * for 2013 Hyundai Azera HG (TI OMAP3530, 800x480 RGB565 linear VRAM @ 0x84000000).
 *
 * - Early phase (before paging_init): uses ARM32's permanent FIX_EARLYCON_MEM_BASE
 *   fixmap slot (preserved across early_fixmap_shutdown()) and buffers early lines in
 *   azera_pre_ramlog[16384].
 * - Post-early_initcall: upgrades to ioremap_wc() for VRAM and two 256 KiB persistent
 *   SDRAM crash-log rings (0x84200000 in VRAM tail + 0x8F800000 in top reserved SDRAM),
 *   flushes all early boot lines into both, commits every printk() with wmb() so warm
 *   reboot back to WinCE lets AzeraInstaller/AzeraChainload save E:\AzeraLinuxPanic.log,
 *   and sends an immediate Hyundai Micom Boot-Alive pulse (E0 01 03) on UART1.
 */
#include <linux/console.h>
#include <linux/font.h>
#include <linux/init.h>
#include <linux/io.h>
#include <linux/serial_core.h>
#include <linux/spinlock.h>
#include <linux/string.h>
#include <asm/fixmap.h>

#define AZERA_FB_PA          0x84000000UL
#define AZERA_FB_W           800
#define AZERA_FB_H           480
#define AZERA_FB_STRIDE      (AZERA_FB_W * 2)              /* 1600 bytes/row */
#define AZERA_FB_FULL_SIZE   (AZERA_FB_STRIDE * AZERA_FB_H) /* 768,000 B */
#define AZERA_FB_TOP_Y       76   /* Keep Row 1 + Row 2 + Row 3 bars visible */
#define AZERA_FB_FG          0xFFFF /* Crisp white RGB565 */
#define AZERA_FB_BG          0x08A4 /* Dark navy RGB565 */
#define AZERA_MAX_ROWS       50
#define AZERA_MAX_COLS       100
#define AZERA_SCROLL_STEP    12

#define OMAP3_UART1_PA       0x4806A000UL
#define OMAP_UART_THR        0x00
#define OMAP_UART_LSR        0x14
#define OMAP_UART_LSR_THRE   0x20

/* Persistent SDRAM Crash Log ("AZLG") — 256 KiB each at 0x84200000 & 0x8F800000 */
#define AZERA_RAMLOG_PA1     0x84200000UL
#define AZERA_RAMLOG_PA2     0x8F800000UL
#define AZERA_RAMLOG_SIZE    0x00040000UL /* 256 KiB */
#define AZERA_RAMLOG_HDR_SZ  16U
#define AZERA_RAMLOG_CAP     (AZERA_RAMLOG_SIZE - AZERA_RAMLOG_HDR_SZ)
#define AZERA_RAMLOG_MAGIC   0x474C5A41U  /* "AZLG" LE */
#define AZERA_PRE_BUF_SZ     16384U

static u16 __iomem *azera_efb_perm;
static u8 __iomem *azera_ramlog1;
static u8 __iomem *azera_ramlog2;
static u32 azera_ramlog_len;
static char azera_pre_buf[AZERA_PRE_BUF_SZ];
static u32 azera_pre_len;

static phys_addr_t azera_efb_cur_page = ~(phys_addr_t)0;
static int azera_efb_col;
static int azera_efb_row;
static bool azera_efb_active;
static const struct font_desc *azera_efb_font;
static char azera_efb_text[AZERA_MAX_ROWS][AZERA_MAX_COLS];
static DEFINE_RAW_SPINLOCK(azera_efb_lock);

static void azera_ramlog_write_slot(u8 __iomem *base, const char *s, unsigned int n, u32 start_off)
{
	unsigned int i;
	u32 pos = start_off;

	if (!base)
		return;
	for (i = 0; i < n; i++) {
		if (pos >= AZERA_RAMLOG_CAP)
			break;
		writeb_relaxed((u8)s[i], base + AZERA_RAMLOG_HDR_SZ + pos);
		pos++;
	}
	writel_relaxed(pos, base + 8);  /* write_pos */
	writel_relaxed(pos, base + 12); /* len */
}

static void azera_ramlog_append(const char *s, unsigned int n)
{
	if (!n)
		return;
	if (!azera_ramlog1 && !azera_ramlog2) {
		unsigned int room = (azera_pre_len < AZERA_PRE_BUF_SZ)
				    ? (AZERA_PRE_BUF_SZ - azera_pre_len) : 0;
		unsigned int take = n < room ? n : room;
		if (take) {
			memcpy(azera_pre_buf + azera_pre_len, s, take);
			azera_pre_len += take;
		}
		return;
	}
	if (azera_ramlog_len >= AZERA_RAMLOG_CAP)
		return;
	azera_ramlog_write_slot(azera_ramlog1, s, n, azera_ramlog_len);
	azera_ramlog_write_slot(azera_ramlog2, s, n, azera_ramlog_len);
	if (azera_ramlog_len + n > AZERA_RAMLOG_CAP)
		azera_ramlog_len = AZERA_RAMLOG_CAP;
	else
		azera_ramlog_len += n;
	wmb();
}

static void __init azera_ramlog_init_slot(u8 __iomem *base)
{
	if (!base)
		return;
	writel_relaxed(AZERA_RAMLOG_MAGIC, base + 0);
	writel_relaxed(1U, base + 4);
	writel_relaxed(0U, base + 8);
	writel_relaxed(0U, base + 12);
}

static inline void azera_efb_putpx(int x, int y, u16 col)
{
	unsigned long off;
	phys_addr_t pa, page;
	u8 __iomem *va;

	if ((unsigned int)x >= AZERA_FB_W || (unsigned int)y >= AZERA_FB_H)
		return;
	if (azera_efb_perm) {
		writew_relaxed(col, azera_efb_perm + y * AZERA_FB_W + x);
		return;
	}
	off = (unsigned long)y * AZERA_FB_STRIDE + (unsigned long)x * 2UL;
	pa = (phys_addr_t)(AZERA_FB_PA + off);
	page = pa & PAGE_MASK;
	if (page != azera_efb_cur_page) {
		set_fixmap_io(FIX_EARLYCON_MEM_BASE, page);
		azera_efb_cur_page = page;
	}
	va = (u8 __iomem *)__fix_to_virt(FIX_EARLYCON_MEM_BASE);
	writew_relaxed(col, (u16 __iomem *)(va + (pa & ~PAGE_MASK)));
}

static void azera_efb_fill_rect(int x0, int y0, int x1, int y1, u16 col)
{
	int y, x;

	for (y = y0; y < y1; y++) {
		for (x = x0; x < x1; x++)
			azera_efb_putpx(x, y, col);
	}
}

static void azera_efb_draw_glyph(int row, int col, unsigned char ch)
{
	int fw, fh, py, px;
	const u8 *glyph;

	if (!azera_efb_font)
		return;
	fw = azera_efb_font->width;
	fh = azera_efb_font->height;
	glyph = (const u8 *)azera_efb_font->data + (size_t)ch * fh;

	if (azera_efb_perm) {
		int dy0 = AZERA_FB_TOP_Y + row * fh;
		int dx0 = col * fw;
		for (py = 0; py < fh; py++) {
			u8 bits = glyph[py];
			u16 __iomem *dst = azera_efb_perm + (dy0 + py) * AZERA_FB_W + dx0;
			for (px = 0; px < fw; px++)
				writew_relaxed((bits & (0x80 >> px)) ? AZERA_FB_FG : AZERA_FB_BG,
					       dst + px);
		}
		return;
	}

	for (py = 0; py < fh; py++) {
		u8 bits = glyph[py];
		int dy = AZERA_FB_TOP_Y + row * fh + py;
		int dx = col * fw;
		for (px = 0; px < fw; px++)
			azera_efb_putpx(dx + px, dy,
					(bits & (0x80 >> px)) ? AZERA_FB_FG : AZERA_FB_BG);
	}
}

static void azera_efb_clear_text_area(void)
{
	memset(azera_efb_text, ' ', sizeof(azera_efb_text));
	azera_efb_fill_rect(0, AZERA_FB_TOP_Y, AZERA_FB_W, AZERA_FB_H, AZERA_FB_BG);
}

static void azera_efb_scroll_up(int max_rows, int max_cols)
{
	int r, c, step = AZERA_SCROLL_STEP;

	if (max_rows > AZERA_MAX_ROWS)
		max_rows = AZERA_MAX_ROWS;
	if (max_cols > AZERA_MAX_COLS)
		max_cols = AZERA_MAX_COLS;

	if (!azera_efb_perm || step >= max_rows) {
		azera_efb_row = 0;
		azera_efb_clear_text_area();
		return;
	}

	memmove(&azera_efb_text[0][0], &azera_efb_text[step][0],
		(size_t)(max_rows - step) * AZERA_MAX_COLS);
	memset(&azera_efb_text[max_rows - step][0], ' ',
	       (size_t)step * AZERA_MAX_COLS);

	for (r = 0; r < max_rows; r++) {
		for (c = 0; c < max_cols; c++)
			azera_efb_draw_glyph(r, c, (unsigned char)azera_efb_text[r][c]);
	}
	azera_efb_row = max_rows - step;
}

static void azera_efb_newline(int max_rows, int max_cols)
{
	azera_efb_col = 0;
	azera_efb_row++;
	if (azera_efb_row >= max_rows)
		azera_efb_scroll_up(max_rows, max_cols);
}

static void azera_efb_putc(unsigned char ch)
{
	int fw, fh, max_cols, max_rows;

	if (!azera_efb_active || !azera_efb_font)
		return;

	fw = azera_efb_font->width;
	fh = azera_efb_font->height;
	max_cols = AZERA_FB_W / fw;
	max_rows = (AZERA_FB_H - AZERA_FB_TOP_Y) / fh;
	if (max_cols > AZERA_MAX_COLS)
		max_cols = AZERA_MAX_COLS;
	if (max_rows > AZERA_MAX_ROWS)
		max_rows = AZERA_MAX_ROWS;

	if (ch == '\r') {
		azera_efb_col = 0;
		return;
	}
	if (ch == '\n') {
		azera_efb_newline(max_rows, max_cols);
		return;
	}
	if (ch < 32 || ch > 126)
		ch = ' ';

	if (azera_efb_col >= max_cols)
		azera_efb_newline(max_rows, max_cols);

	azera_efb_text[azera_efb_row][azera_efb_col] = (char)ch;
	azera_efb_draw_glyph(azera_efb_row, azera_efb_col, ch);
	azera_efb_col++;
}

static void azera_efb_write(struct console *con, const char *s, unsigned int n)
{
	unsigned int i;
	unsigned long flags;
	bool locked;

	if (!azera_efb_active)
		return;
	locked = raw_spin_trylock_irqsave(&azera_efb_lock, flags);
	azera_ramlog_append(s, n);
	/* Always refresh fixmap PTE once per write so paging_init() ->
	 * early_fixmap_shutdown() transitions are 100% transparent! */
	if (!azera_efb_perm)
		azera_efb_cur_page = ~(phys_addr_t)0;
	for (i = 0; i < n; i++)
		azera_efb_putc((unsigned char)s[i]);
	if (locked)
		raw_spin_unlock_irqrestore(&azera_efb_lock, flags);
}

/*
 * Send one raw Hyundai Micom Boot-Alive frame (E0 01 03) directly over OMAP3530 UART1
 * (0x4806A000, left clocked @ 38400 8N1 by WinCE) at early_initcall so the external
 * vehicle Micom never watchdog-resets the AP while drivers are probing.
 */
static bool __init azera_efb_ping_micom_uart1(void)
{
	/* [SYN=0x16, FN=0x00, DEV=0xE0, LEN=0x01, FUN=0x03, XOR=0xE2] */
	static const u8 alive[6] = { 0x16, 0x00, 0xE0, 0x01, 0x03, 0xE2 };
	void __iomem *u1;
	int i, timeout;

	u1 = ioremap(OMAP3_UART1_PA, 0x100);
	if (!u1)
		return false;

	for (i = 0; i < (int)sizeof(alive); i++) {
		for (timeout = 0; timeout < 50000; timeout++) {
			if (readb(u1 + OMAP_UART_LSR) & OMAP_UART_LSR_THRE)
				break;
			cpu_relax();
		}
		if (timeout >= 50000) {
			iounmap(u1);
			return false;
		}
		writeb(alive[i], u1 + OMAP_UART_THR);
	}

	iounmap(u1);
	return true;
}

static int __init azera_efb_upgrade_mapping(void)
{
	u16 __iomem *perm;
	u8 __iomem *r1, *r2;
	unsigned long flags;
	bool micom_ok;

	if (!azera_efb_active)
		return 0;

	perm = ioremap_wc(AZERA_FB_PA, AZERA_FB_FULL_SIZE);
	r1 = ioremap_wc(AZERA_RAMLOG_PA1, AZERA_RAMLOG_SIZE);
	r2 = ioremap_wc(AZERA_RAMLOG_PA2, AZERA_RAMLOG_SIZE);

	raw_spin_lock_irqsave(&azera_efb_lock, flags);
	if (perm)
		azera_efb_perm = perm;
	azera_ramlog_init_slot(r1);
	azera_ramlog_init_slot(r2);
	azera_ramlog1 = r1;
	azera_ramlog2 = r2;
	azera_ramlog_len = 0;
	if (azera_pre_len > 0)
		azera_ramlog_append(azera_pre_buf, azera_pre_len);
	raw_spin_unlock_irqrestore(&azera_efb_lock, flags);

	/* Paint bright CYAN milestone block in Row-3 right corner (early_initcall OK) */
	azera_efb_fill_rect(600, 52, 800, 72, 0x07FF);

	micom_ok = azera_efb_ping_micom_uart1();
	pr_info("[AZERA-EARLYFB] ioremap_wc=%s RAMLOG=%s/%s UART1_Micom_E0_03=%s\n",
		perm ? "OK" : "FAIL", r1 ? "842M" : "NO", r2 ? "8F8M" : "NO",
		micom_ok ? "SENT" : "SKIP");
	return 0;
}
early_initcall(azera_efb_upgrade_mapping);

static int __init azera_earlyfb_setup(struct earlycon_device *dev, const char *opt)
{
	u32 midr;

	/* Only run on OMAP3530 Cortex-A8 (MIDR part 0xC08), never on QEMU Cortex-A15 */
	asm("mrc p15, 0, %0, c0, c0, 0" : "=r"(midr));
	if (((midr >> 4) & 0xFFF) != 0xC08)
		return -ENODEV;

	azera_efb_font = find_font("VGA8x8");
	if (!azera_efb_font)
		azera_efb_font = find_font("VGA8x16");
	if (!azera_efb_font)
		azera_efb_font = get_default_font(AZERA_FB_W, AZERA_FB_H, BIT(7), BIT(15));
	if (!azera_efb_font)
		return -ENODEV;

	memset(azera_efb_text, ' ', sizeof(azera_efb_text));
	azera_efb_perm = NULL;
	azera_ramlog1 = NULL;
	azera_ramlog2 = NULL;
	azera_ramlog_len = 0;
	azera_pre_len = 0;
	azera_efb_cur_page = ~(phys_addr_t)0;
	azera_efb_col = 0;
	azera_efb_row = 0;
	azera_efb_active = true;
	azera_efb_fill_rect(600, 28, 800, 52, 0xFFFF);
	{
		char hdr[96];
		int n = snprintf(hdr, sizeof(hdr),
				 "[AZERA-EARLYFB] RAMLOG+SCROLL MIDR=0x%08x\n", midr);
		if (n > 0)
			azera_efb_write(dev->con, hdr, (unsigned int)n);
	}

	dev->con->write = azera_efb_write;
	return 0;
}
EARLYCON_DECLARE(azerafb, azera_earlyfb_setup);
