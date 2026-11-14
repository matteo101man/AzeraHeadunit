# Bluetooth/phone reverse engineering execution

Executed offline on 2026-10-08. Start with [contracts.md](contracts.md), [integration-status.md](integration-status.md), and [coverage-summary.json](coverage-summary.json).

The 13 available native CE application/dependency binaries have an address-indexed Ghidra corpus. This is a decompiled approximation, not recovered original source or a rebuilt OEM executable. All recorded unwind entries are represented; residual executable gaps and semantic warnings remain explicit in each coverage report. Module and MICOM firmware are separate inputs.

## Reproduce and query

From the workspace root in PowerShell:

```powershell
python analysis/bluetooth-re/inventory.py
python analysis/bluetooth-re/run_corpus.py
python analysis/bluetooth-re/extract_contract_data.py
python analysis/bluetooth-re/validate_recovered_contracts.py
python analysis/bluetooth-re/scan_external_dispatch.py
python analysis/bluetooth-re/query.py btNeoP.exe function 0x69770
python analysis/bluetooth-re/query.py btNeoP.exe coverage
```

The default runner imports originals; for an existing project use `--reexport`. Use `--only btNeoP.exe` to keep analysis bounded. `--reexport --repair --only btNeoP.exe` repairs overlapping/missing CE unwind boundaries. Canonical Ghidra scripts are in `scripts/`; runner logs are in `logs/`. Java 21 and the verified portable Ghidra 12.1.4 installation are recorded by the runner. No installer or original application modification was needed.

Project: `projects/AzeraBluetooth.gpr`. Each `corpus/<binary>/` contains `index.json`, `coverage.json`, `failures.json`, `semantic-warnings.json`, `symbols.json`, and `functions/<VA>.c/.asm/.json`. Function metadata distinguishes actual call references from entry/data references; `.pdata` references alone do not prove a live caller. Ordinal names are resolved against recovered CE exports in `ordinal-maps.json`.

`summarize.py` verifies original hashes and complete artifact membership. It compares the repeated btNeoP export with `btNeoP-inventory-before-repeat.json`. This verifies export stability from the saved project, not a second independent clean import. Initial logs contain a repaired script compilation failure and an optional Windows resource analyzer failure; consult final corpus reports and the final successful exports.

## Validation evidence

- `recovered-contract-validation.json`: 11 original ARM cases for factory playback toggle, rejection gates, and service notification writes.
- `external-dispatch-validation.json`: 256 ordinary C9 dispatcher branches plus all 256 C9/52 payload values. Leaf interception only establishes branch destinations; navigation executes the original handler and intercepts the terminal streaming operation.
- `module-tables.json`: all 146 command forms and 92 response forms, including raw records and logical argument counts.
- `module-response-callbacks.json`: callback registrations recovered from the original constructor, linked to response prefixes.
- `database-schema.json`: read-only inspection of four offline database backups. All integrity checks passed. Contains saved device identifiers; treat this as local owner data.

No headunit deployment, serial commands, live calls, database writes, or Homebrew binary changes were performed in this execution. Existing Homebrew routing and previous/next code remains the current candidate. See integration status for why additional controls cannot yet be exposed correctly.
