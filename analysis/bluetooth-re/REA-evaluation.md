# REA fit for this headunit

Reviewed 2026-10-09. REA exposes native pseudocode, assembly, cross-references
and evidence through agent/CLI tooling using existing analysis engines:
https://github.com/morluto/rea

Its documented Windows Ghidra provider admits x86/x64 native PE applications,
and excludes DLLs and other architectures:
https://github.com/morluto/rea/blob/main/docs/windows-ghidra-p0.md

Our VoiceHandler and audioout targets are ARM Windows CE binaries, including a
DLL. That supported Windows boundary cannot cover this analysis. No installation,
agent configuration changes, dependency downloads, or source clone were made.
Continue with the existing Ghidra corpus and original-ARM validation. Reconsider
REA if its documented provider boundary expands to these targets; no performance
benefit for this workspace has been measured.
