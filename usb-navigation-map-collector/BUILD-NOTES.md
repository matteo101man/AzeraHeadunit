# Targeted navigation traffic lookup collector

Navigation-controller-agree starts the original navigation binary before the
controller and Media. It opens the primary map successfully, then fails to open
the configured `NA_LE.haftlt`. `InitNavi_Step1` returns -1015 (r4=FFFFFC09 at
12648), takes the original error branch and returns before InitMap/Step2/Step3.
The trace logs `navi app end ... 1`. This establishes a required missing file
in this initialization sequence; it does not establish that returning it will
resolve every remaining navigation dependency.

`source/prepare.py` generates an exact-file variant from the original primary
map collector and its ARM executable tests. It preserves the original package.
Only `\DiskA2\MAP\MAPDATA\NA_LE.haftlt` is opened from internal storage.
All writes are confined to numbered runs under USB DiskB's
`Azera-navigation-map-backup`. Copy/readback byte counts and CRC32 must match
before the final filename is created. No registry, driver, firmware, or install
actions are performed. This collector excludes the large primary/numbered maps.

Run prepare.py, build.py, then validate.py with the existing project Python/tools.
The verifier executes the generated ARM binary with modeled CE APIs and verifies
source preservation and exact-file read restrictions. Physical device behavior
still requires a trial. The output README contains the headunit launch path.
