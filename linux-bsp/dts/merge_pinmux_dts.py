"""Merge all 219 verified OMAP3530 PADCONF pinmux entries from
native-firmware/docs/padconf-pinmux.json plus the verified Audio (AK5701 +
McBSP1/2 SAF7730) and Micom (UART1 38400 bps) nodes into
linux-bsp/dts/omap3-hyundai-azera-hg.dts.
"""

from __future__ import annotations

import json
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PINMUX_JSON = ROOT / "native-firmware" / "docs" / "padconf-pinmux.json"
DTS_PATH = ROOT / "linux-bsp" / "dts" / "omap3-hyundai-azera-hg.dts"


def classify_group(pad: dict) -> str:
    sig = pad["active_signal"].lower()
    name = pad["pad_name"].lower()
    if pad["domain"] == "wkup":
        return "wkup_pins"
    if sig.startswith("sdrc_") or name.startswith("sdrc_"):
        return "sdrc_pins"
    if sig.startswith("gpmc_"):
        return "gpmc_pins"
    if sig.startswith("dss_"):
        return "dss_dpi_pins"
    if sig.startswith("mcspi1_"):
        return "mcspi1_pins"
    if sig.startswith("mcspi2_"):
        return "mcspi2_pins"
    if sig.startswith("mcspi3_"):
        return "mcspi3_pins"
    if sig.startswith("mcbsp1_"):
        return "mcbsp1_pins"
    if sig.startswith("mcbsp2_"):
        return "mcbsp2_pins"
    if sig.startswith("mcbsp"):
        return "mcbsp_aux_pins"
    if sig.startswith("cam_"):
        return "isp_bt656_pins"
    if sig.startswith("sdmmc1_") or sig.startswith("mmc1_"):
        return "mmc1_pins"
    if sig.startswith("sdmmc2_") or sig.startswith("mmc2_"):
        return "mmc2_pins"
    if sig.startswith("hsusb0_"):
        return "hsusb0_pins"
    if sig.startswith("i2c1_"):
        return "i2c1_pins"
    if sig.startswith("i2c2_"):
        return "i2c2_pins"
    if sig.startswith("i2c3_"):
        return "i2c3_pins"
    if sig.startswith("uart1_"):
        return "uart1_pins"
    if sig.startswith("uart2_"):
        return "uart2_pins"
    if sig.startswith("uart3_"):
        return "uart3_pins"
    if sig.startswith("gpio_"):
        return "board_gpio_pins"
    return "misc_core_pins"


def format_pinctrl_blocks(pinmux: dict) -> str:
    core_groups: dict[str, list[dict]] = defaultdict(list)
    wkup_pads: list[dict] = []
    for pad in pinmux["pads"]:
        if pad["domain"] == "wkup":
            wkup_pads.append(pad)
        else:
            core_groups[classify_group(pad)].append(pad)

    group_order = [
        "dss_dpi_pins",
        "mcspi1_pins",
        "mcspi2_pins",
        "mcspi3_pins",
        "mcbsp1_pins",
        "mcbsp2_pins",
        "mcbsp_aux_pins",
        "isp_bt656_pins",
        "mmc1_pins",
        "mmc2_pins",
        "hsusb0_pins",
        "i2c1_pins",
        "i2c2_pins",
        "i2c3_pins",
        "uart1_pins",
        "uart2_pins",
        "uart3_pins",
        "gpmc_pins",
        "board_gpio_pins",
        "sdrc_pins",
        "misc_core_pins",
    ]

    lines = [
        "&omap3_pmx_core {",
        "\t/*",
        f"\t * Auto-merged from native-firmware/docs/padconf-pinmux.json",
        f"\t * Total verified pads: {pinmux['counts']['total_unique_pads']} "
        f"(xldrinand={pinmux['counts']['xldrinand_pads']}, "
        f"ebootinand={pinmux['counts']['ebootinand_pads']}, "
        f"nk_overrides={pinmux['counts']['nk_override_pads']})",
        "\t * Recovered by executing real ARMv7 pinmux routines in Unicorn.",
        "\t */",
    ]
    for grp in group_order:
        pads = core_groups.get(grp)
        if not pads:
            continue
        lines.append(f"\t{grp}: pinmux-{grp.replace('_', '-')} {{")
        lines.append("\t\tpinctrl-single,pins = <")
        for p in sorted(pads, key=lambda x: int(x["pa"], 16)):
            lines.append(f"\t\t\t{p['dts_macro']}")
        lines.append("\t\t>;")
        lines.append("\t};")
        lines.append("")
    lines.append("};")
    lines.append("")
    lines.append("&omap3_pmx_wkup {")
    lines.append("\twkup_pins: pinmux-wkup-pins {")
    lines.append("\t\tpinctrl-single,pins = <")
    for p in sorted(wkup_pads, key=lambda x: int(x["pa"], 16)):
        lines.append(f"\t\t\t{p['dts_macro']}")
    lines.append("\t\t>;")
    lines.append("\t};")
    lines.append("};")
    return "\n".join(lines)


def main() -> int:
    pinmux = json.loads(PINMUX_JSON.read_text(encoding="utf-8"))
    dts = DTS_PATH.read_text(encoding="utf-8")

    # 1. Replace PADCONF_PINMUX_PLACEHOLDER block
    start_marker = "&omap3_pmx_core {"
    end_marker = "/* Display Subsystem (DSS / DISPC at 0x48050000, IRQ 25) */"
    s_idx = dts.index(start_marker)
    e_idx = dts.index(end_marker)
    merged_pinmux = format_pinctrl_blocks(pinmux)
    dts = dts[:s_idx] + merged_pinmux + "\n\n" + dts[e_idx:]

    # 2. Update I2C3 comment (SAF7730 is controlled by Micom over UART1, not I2C3)
    dts = dts.replace(
        "/* I2C3 (0x48060000): Board Audio DSP (SAF7730) / Auxiliary I2C */",
        "/* I2C3 (0x48060000): Auxiliary I2C (SAF7730 is Micom-controlled over UART1) */",
    )

    # 3. Add AKM AK5701 Stereo Mic ADC on McSPI1 CS0 + GPIO27 (recovered from saf7730wav.dll)
    ak5701_node = """\t/*
\t * AKM AK5701 Stereo Microphone ADC (I2S Master -> McBSP1 RX)
\t * Verified from saf7730wav.dll: McSPI1 CS0, Mode 0, 3.0 MHz, 16-bit TX-only,
\t * GPIO27 (gpio1[27]) active-low PDN reset.
\t */
\tazera_ak5701: audio-adc@0 {
\t\tcompatible = "hyundai,azera-ak5701";
\t\treg = <0>; /* McSPI1 Channel 0 (CS0) */
\t\tspi-max-frequency = <3000000>;
\t\tpdn-gpios = <&gpio1 27 GPIO_ACTIVE_LOW>; /* GPIO27 */
\t\thyundai,mic-boost-db = <15>;
\t};

\tazera_backlight: digen-lcd@3 {"""
    if "azera_ak5701" not in dts:
        dts = dts.replace("\tazera_backlight: digen-lcd@3 {", ak5701_node, 1)

    # 4. Update McBSP1 & McBSP2 comments/properties to match saf7730wav.dll verified roles
    old_mcbsp = """/* McBSP1 (0x48074000): Auxiliary / BT SCO audio (HKLM\\Drivers\\BuiltIn\\MCP1) */
&mcbsp1 {
\tstatus = "okay";
};

/* McBSP2 (0x49022000): Main I2S/TDM audio to SAF7730 DSP (HKLM\\Drivers\\BuiltIn\\MCP2) */
&mcbsp2 {
\tstatus = "okay";
};"""
    new_mcbsp = """/*
 * McBSP1 (0x48074000): Main Media TX (I2S Master, external 11.2896 MHz MCBSP_CLKS
 * via CONTROL_DEVCONF0[2]) + AK5701 Mic RX (I2S Slave). Verified from saf7730wav.dll.
 */
&mcbsp1 {
\tstatus = "okay";
\tpinctrl-names = "default";
\tpinctrl-0 = <&mcbsp1_pins>;
};

/*
 * McBSP2 (0x49022000): Nav/System Audio TX to SAF7730 DSP (I2S Master, internal
 * 96 MHz PER_96M_FCLK / CLKGDV=67 -> 44.118 kHz). Verified from saf7730wav.dll.
 */
&mcbsp2 {
\tstatus = "okay";
\tpinctrl-names = "default";
\tpinctrl-0 = <&mcbsp2_pins>;
};"""
    if old_mcbsp in dts:
        dts = dts.replace(old_mcbsp, new_mcbsp, 1)

    # 5. Add Hyundai Micom serdev child node on UART1 (38400 8N1, verified from omap2430_micommgr_cdp.dll)
    old_uart1 = """/* UART1 (0x4806A000, IRQ 72): Vehicle Micom (MIM1: / omap2430_micommgr_cdp.dll) */
&uart1 {
\tstatus = "okay";
};"""
    new_uart1 = """/*
 * UART1 (0x4806A000, IRQ 72): Hyundai Vehicle Micom (MIM1: / MIM2:)
 * Verified from omap2430_micommgr_cdp.dll: 38400 bps 8N1, 0x16 SYN + FN + XOR,
 * 0x06 ACK -> 0x01 RST handshake, 6 ms inter-frame TX guard.
 */
&uart1 {
\tstatus = "okay";
\tpinctrl-names = "default";
\tpinctrl-0 = <&uart1_pins>;

\tazera_micom: micom {
\t\tcompatible = "hyundai,azera-hg-micom";
\t\tcurrent-speed = <38400>;
\t};
};"""
    if old_uart1 in dts:
        dts = dts.replace(old_uart1, new_uart1, 1)

    # Ensure omap3_pmx_core pinctrl header include is present
    if "omap3.h" not in dts:
        dts = dts.replace(
            '#include <dt-bindings/interrupt-controller/irq.h>\n',
            '#include <dt-bindings/interrupt-controller/irq.h>\n#include <dt-bindings/pinctrl/omap.h>\n',
            1,
        )

    DTS_PATH.write_text(dts, encoding="utf-8", newline="\n")
    core_cnt = sum(1 for p in pinmux["pads"] if p["domain"] != "wkup")
    wkup_cnt = sum(1 for p in pinmux["pads"] if p["domain"] == "wkup")
    print(f"Merged {core_cnt} core1 + {wkup_cnt} wkup = {core_cnt + wkup_cnt} verified PADCONF pads + AK5701/McBSP/Micom nodes into {DTS_PATH}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
