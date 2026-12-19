# ESP32 NVS Demo (Arduino `Preferences`)

A small class assignment example for **NVS (Non-Volatile Storage)** on an ESP32.
The sketch saves a few settings in flash, prints them over Serial, and lets you
change them from the Serial Monitor. Reset or power-cycle the board and the
values are still there.

## What is NVS?

NVS is a small key-value store kept in the ESP32's flash memory. It is managed
by the ESP-IDF NVS library, and `Preferences.h` is the Arduino wrapper around
it. Values saved in NVS survive a reset, power-off, deep sleep wake-up, or
battery change.

Use NVS for small settings such as device names, calibration numbers, flags,
or counters. It is not meant for fast, continuous logging: flash has limited
write cycles (NVS spreads writes across flash to reduce wear, but still avoid
writing on every loop).

## What this sketch saves

All keys live in the namespace `rg_nvs_demo`.

| Key in NVS | Type | Default | Meaning |
|---|---|---|---|
| `boot_count` | `uint32` | `1` | Incremented and saved once on every boot |
| `device_name` | `String` | `esp32-lab` | Device label, 1–32 characters |
| `interval_s` | `uint32` | `30` | Sample interval, 1–3600 seconds |
| `calib_gain` | `float` | `1.00` | Calibration gain, 0.1–10.0 |
| `enabled` | `bool` | `off` | Feature flag |

The namespace and every key name must be **15 characters or fewer**; NVS keys
are also case-sensitive. The names above are kept short on purpose.

## Hardware and software

- Any ESP32 board (ESP32, ESP32-S3, ESP32-C3, etc.)
- Arduino IDE with the ESP32 Arduino core 3.x
- USB cable
- No Wi-Fi, sensors, or extra wiring are needed.

## How to run

1. Open `nvs_demo/nvs_demo.ino` in Arduino IDE.
2. Select your ESP32 board and the correct port.
3. Upload the sketch.
4. Open **Serial Monitor** and set the baud rate to **115200**.
5. Type a command and press Enter.

## Commands

| Command | What it does |
|---|---|
| `status` | Print the current values from NVS |
| `help` | Show the command list |
| `boot` | Add 1 to `boot_count` and save it (tests a manual write) |
| `name <text>` | Save `device_name` (1–32 characters); `name=text` also works |
| `interval <seconds>` | Save `interval_s` (1–3600) |
| `gain <value>` | Save `calib_gain` (0.1–10.0) |
| `enabled on` / `enabled off` | Save the boolean flag (`true`/`false` and `1`/`0` also work) |
| `clear` | Erase the `rg_nvs_demo` namespace and write defaults again |

Invalid values are rejected with a short usage message and nothing is saved.

## Test that it persists

1. Upload the sketch and open Serial Monitor at 115200.
2. The first boot should show `boot_count : 1` and the defaults.
3. Send these commands one by one:

   ```text
   name lab-node-01
   interval 15
   gain 1.25
   enabled on
   status
   ```

4. Press the board's **EN / RST** button, or unplug and reconnect power.
5. Open Serial Monitor again. `boot_count` should now be `2`, and
   `device_name`, `interval_s`, `calib_gain`, and `enabled` should still have the
   values you saved.
6. Send `clear` to erase the namespace and return to defaults. After that the
   next reset starts again with `boot_count : 1`.

Example first-boot output (the `free entries` number depends on your partition
table):

```text
RG-IoT-Learn | ESP32 NVS (Preferences) demo
Values are stored in flash and survive reset / power loss.
---- NVS values (namespace: rg_nvs_demo) ----
device_name : esp32-lab
interval_s  : 30 s
calib_gain  : 1.00
enabled     : off
boot_count  : 1
free entries: 495
--------------------------------------------

Commands (type then press Enter):
  status              show current values
  help                show this help
  boot                add 1 to boot_count and save it
  name <text>         save device_name (1..32 chars)
  interval <seconds>  save interval_s (1..3600)
  gain <value>        save calib_gain (0.1..10.0)
  enabled on|off      save enabled bool
  clear               erase namespace and restore defaults
```

## How it works

- `prefs.begin("rg_nvs_demo", false)` opens the namespace for reading and
  writing (`false` means not read-only).
- `loadSettings()` checks each key with `isKey()`, then reads it with
  `getUInt()`, `getString()`, `getFloat()`, or `getBool()`. If a key is missing
  on first boot, the sketch writes its default once.
- Every command calls the matching `putUInt()`, `putString()`, `putFloat()`, or
  `putBool()` to store the new value in NVS, then updates the variable kept in
  RAM for quick display.
- `clear` calls `prefs.clear()`, which erases only the current namespace, then
  writes the defaults again.
- `prefs.freeEntries()` in the status display shows how many NVS entries are
  still free in the current partition.

## Notes and limits

- NVS is for small key-value data, not large files or streams.
- Avoid writing on every loop iteration. This sketch writes only at boot and
  when you type a command (NVS wear-levels flash, but write endurance is still
  finite).
- `boot_count` increments once per boot; the `boot` command lets you test a
  manual write without resetting.
- `clear` only removes keys in `rg_nvs_demo`; other namespaces/partitions are
  untouched.
- A read-only use case can use `prefs.begin("rg_nvs_demo", true)`, and must not
  call `put*()` or `clear()` in that mode.
