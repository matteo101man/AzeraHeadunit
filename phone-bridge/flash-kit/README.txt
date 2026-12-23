ESP32 flash kit - G Market Wi-Fi bridge (Hosyond ESP32-S3 N16R8)
===================================================================

Which USB-C port?
  The board has two USB-C ports. For everything here use the one marked
  UART / COM (the USB-to-serial chip). The other one ("USB" / native) is the
  one that later goes to the car. Use a cable that carries data, not a
  charge-only cable.

Steps (double-click each file; they stop and explain if anything is wrong)
  0-board-info.cmd     optional: shows the chip, flash size, MAC, and whether
                       you already have a verified backup of this board.
  1-backup-esp32.cmd   ALWAYS FIRST. Reads the entire flash chip (16 MB,
                       a few minutes) to D:\AzeraTools\esp32-backups, then has
                       the chip check the copy. Creates <file>.verified.
  2-flash-esp32.cmd    Writes the G Market bridge firmware and verifies it.
                       Refuses to run unless step 1 made a verified backup of
                       THIS board (matched by its MAC address).
  3-restore-esp32.cmd  Puts the backup back, byte for byte (asks you to type
                       YES). Use it if you ever want the board's original
                       firmware again.
  4-monitor-esp32.cmd  Shows the board's log. Press the board's RESET button
                       to see it from the start. Ctrl+C to quit.

If a step can't connect to the board
  Hold BOOT, tap RESET (RST/EN), release BOOT, then run the step again.
  If no COM port appears at all, Windows may need the board's USB-serial
  driver (CH343/CH340 or CP210x, depending on the board revision).

After flashing: first checks (4-monitor-esp32.cmd)
  - The log should show the bridge starting and a 60-second Bluetooth pairing
    window with a six-digit PIN. Press BOOT later to reopen pairing.
  - Nothing connects to Wi-Fi yet: the car (G Market Settings > Wi-Fi) picks
    the network once the board is plugged into the car.

What is on the board after step 2
  The "network" image: Bluetooth bridge to the iPhone (files, song info for
  lyrics), Wi-Fi station, the PPP link to the head unit, and the cloud gateway
  to the G Market backend (api-ebzvtrzb7a-uc.a.run.app). Same 8 MB layout with
  PSRAM off; the rest of the 16 MB chip is unused.

None of this has been tried on a physical board yet - stop at the first
error and send me what the window says.
