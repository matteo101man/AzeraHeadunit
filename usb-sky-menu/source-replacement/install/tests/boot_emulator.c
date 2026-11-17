/* EMULATOR-ONLY GMarketBoot (tests/run_isv_native.py; never packaged): identical
 * to GMarketBoot.exe except every \DiskA3 / \DiskB path is read under the
 * emulator's shared folder, because the emulator's RAM store cannot hold the
 * install. Only this launcher itself sits in RAM at \DiskA3\Isv\MatWindowsCE_ha.exe. */
#define IA_EMULATOR_ROOT L"\\DiskA\\__gmarket_isv\\root"
#include "../boot.c"
