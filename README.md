# AzeraHeadunit

Latest continuation: [PC maintenance, audio and actual iOS capture evidence](integration-lab/STATUS-pc-audio-iphone.md).

Private development workspace for a native Windows CE replacement headunit
interface and phone/network integration for a Hyundai Azera. The active
application is `usb-sky-menu/source-replacement`; current integration notes are
in `integration-lab` and the wired iPhone receiver work is in `carplay-ce`.

This is work in progress. Emulator and ARM fixture results are scoped in each
report; they do not imply physical car or phone acceptance. No production
CarPlay session is available yet. Preserve the original firmware and recovery
path before attempting any later hardware installation.

The repository contains project sources, artwork, build/test scripts, reference
fetchers and development reports, including earlier USB tools. Local SDKs,
emulator installations, extracted proprietary firmware/maps, device backups,
generated binaries/caches and private pairing credentials are excluded. Existing
local reports may reference those omitted files and machine-specific paths;
this source snapshot is not a standalone redistributable firmware image.

Start with `integration-lab/README.md`, `carplay-ce/README.md`, and
`usb-sky-menu/source-replacement/README.md`. Downloaded dependencies retain their
own licences. The CarPlay port is based on LIVI by Lasse Heitgres
(https://github.com/f-io/LIVI); see `carplay-ce/LICENSE` and `carplay-ce/NOTICE`.
