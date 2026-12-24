# How the mouse is talked to

The 2E MG330 is USB `1bcf:08b8`, with a Sunplus SPCP6651 inside. Its settings live in a 2 KB EEPROM, reached through feature reports on its second interface: `0x40` carries a command and `0x41` data, seven bytes each. This was worked out from the vendor's Windows software and checked against a mouse.

## Commands

| Bytes after `0x40` | What it does |
| --- | --- |
| `01 hi lo value` | Write a byte of RAM |
| `05 00 addr b0 b1 b2 count` | Write 1–3 settings below `0xc0`: used at once, stored with a new checksum 200–800 ms later |
| `07 hi lo lenhi lenlo` | Write EEPROM; the bytes follow in `0x41` reports, padded with `ff` |
| `09 hi lo lenhi lenlo` | Read EEPROM, through `0x41` |
| `0d` | Chip id: `46 3a …` |
| `0e` | Restart, which is how a new report rate starts |

Until a `05` write is stored, reading gives the old value. Input report `0x42` says a setting was changed on the mouse itself.

## EEPROM

Each section is followed by a checksum: the sum of its bytes, xor `0x5a`.

| Address | What |
| --- | --- |
| `000`–`0a2` | General: report rate (`004` bits 4–5, `008` bit 3), last DPI stage (`02b`), DPI steps (`02c`, a nibble each), stage colors (`057`, RGB) |
| `0a4`–`0be` | State: profile (`0a4`), light mode + `81` (`0a5`), DPI stage (`0a6`) |
| `0c0`, `0f1`, `122` | Button tables of 12 × 4 bytes: office, game, and one unused |
| `1f0`–`3ef` | Macros |
| `3f0`–`3f7`, `400`–`70f` | **Firmware patch. Never write here.** |
| `3f8`–`3fe` | Light: 7 − speed, and bit 7 of `3f9` for full brightness; the live copy is in RAM at `7c4` |
| `710`– | The vendor's recoil macros |

Office is profile `00` and game is `f1`. The high half of the game value picks a recoil macro, and `f` is none. **`01` picks the first one, and hung the mouse until it was unplugged.**

## Button codes

| Code | What |
| --- | --- |
| `00` | Nothing |
| `01 mask` | Mouse button: 1 left, 2 right, 4 middle, 8 back, 10 forward |
| `02 mods key key` | Keys, as HID usages; mods 1 Ctrl, 2 Shift, 4 Alt, 8 Super |
| `03 hi lo` | Media and application keys, as HID consumer usages |
| `04 n` | 1 power off, 2 sleep, 3 wake |
| `05 01` | Low DPI while held |
| `06 flags hi lo` | Rapid click: count − 1, `10`, `80` for as long as held; interval in ms |
| `07 80 f0`, `07 81 f0` | Office, game |
| `08`, `0e` | Light on or off, next light mode |
| `09 n` | DPI: 0 loop, 1 up, 2 down |
| `0c` | Next report rate |
| `10 hi lo n` | Macro |
