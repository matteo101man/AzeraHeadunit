# SPDX-License-Identifier: GPL-2.0-only
# Out-of-tree / kernel-tree Kbuild Makefile for Hyundai Azera HG (OMAP3530) BSP

obj-$(CONFIG_AZERA_MICOM)         += drivers/azera_micom.o
obj-$(CONFIG_AZERA_SAF7730)       += drivers/azera_saf7730.o
obj-$(CONFIG_AZERA_SPI_BACKLIGHT) += drivers/azera_spi_backlight.o
obj-$(CONFIG_AZERA_DIGEN_TOUCH)   += drivers/azera_digen_touch.o

KDIR ?= /lib/modules/$(shell uname -r)/build

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
