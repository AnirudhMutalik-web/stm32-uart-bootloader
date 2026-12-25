# Bare-Metal STM32F103 UART Bootloader

[![CI](https://github.com/AnirudhMutalik-web/stm32-uart-bootloader/actions/workflows/ci.yml/badge.svg)](https://github.com/AnirudhMutalik-web/stm32-uart-bootloader/actions/workflows/ci.yml)

Bare-metal UART bootloader with `FWI1` image validation, CRC32 checking, and interrupted-update recovery for the STM32F103 Blue Pill (freestanding C11, no HAL/CMSIS, 64 KB flash / 20 KB RAM).

## Hardware & Status LED
- **UART1:** `PA9` (TX), `PA10` (RX) at `115200` baud, 8N1 (internal 8 MHz clock in bootloader)
- **LED (`PC13`, active low):**
  - Fast blink (`150 ms`): recovery mode (update flag set, invalid image, or active host session)
  - 3 quick flashes at `2 s`: handing over to a verified app
  - Slow blink (`500 ms`): demo app running

## Flash Memory Map (64 KB)
| Range | Size | Purpose |
| :--- | :--- | :--- |
| `0x08000000` - `0x08003FFF` | 16 KB | Bootloader (never touched by `flash.c`) |
| `0x08004000` - `0x080041FF` | 512 B | `FWI1` header area (16-byte header, rest `0xFF`) |
| `0x08004200` - `0x0800FBFF` | 47,616 B | App firmware (512 B aligned vector table for `SCB->VTOR`) |
| `0x0800FC00` - `0x0800FFFF` | 1 KB | Update flag page (`0x54445055` / `"UPDT"` when updating) |

## Image Header (`FWI1`, 16 bytes at `0x08004000`, little-endian)
- `[0]` `magic`: `0x31495746` (`"FWI1"`)
- `[4]` `size`: multiple of 4, `64..47616`
- `[8]` `crc32`: CRC32 over firmware bytes (matches Python `zlib.crc32`; detects accidental damage, not security)
- `[12]` `reserved`: must be `0`

`image_check()` also checks the vector table at `0x08004200` (4-byte aligned SP in `(0x20000000, 0x20005000]`, Thumb-tagged reset vector inside the firmware).

## Serial Protocol (stop-and-wait, little-endian)
`SOF (0xA5) | TYPE (1) | SEQ (1) | LEN (0..68) | PAYLOAD (LEN) | CRC32 (4)`

CRC32 covers `TYPE`, `SEQ`, `LEN`, and `PAYLOAD` (not `SOF`). Stalled frames (`>100 ms`) are dropped.

| Frame | Code | Payload |
| :--- | :--- | :--- |
| `PING` | `0x01` | Empty; `ACK` returns `[1, 0]` |
| `ECHO` | `0x02` | `0..68` bytes; echoed back in `ACK` |
| `BEGIN` | `0x10` | `fw_size` (`u32`) + `fw_crc32` (`u32`); sets flag, erases app |
| `DATA` | `0x11` | `offset` (`u32`) + `2..64` firmware bytes (even, idempotent retries) |
| `FINISH` | `0x12` | Empty; writes header last, verifies image, clears flag, boots app |
| `ACK` | `0x06` | Command-specific |
| `NACK` | `0x15` | Reason: `1` BAD_CRC, `2` BAD_LEN, `3` BAD_TYPE, `4` BAD_STATE, `5` BAD_ARG, `6` FLASH, `7` BAD_IMAGE |

## Safe Update & Recovery Flow
1. On reset, any value other than `0xFFFFFFFF` at `0x0800FC00` enters recovery mode (catches torn writes).
2. Recovery mode (flag set or invalid image) prints the reason and stays in the protocol loop indefinitely.
3. Valid boot waits `2 s` for a host frame, otherwise resets `GPIOA`/`GPIOC`/`USART1`, sets `SCB->VTOR = 0x08004200`, and jumps to the app.
4. `BEGIN` sets the flag before erasing app pages; `FINISH` writes the `FWI1` header last and clears the flag only after `image_check()` returns `IMAGE_OK`.

## Build, Tests & Upload
```bash
make boot app flashtest crctest pingtest
mkdir -p build/host
gcc -std=c11 -Wall -Wextra -Werror -Wconversion -Icommon tests/crc32_file.c common/crc32.c -o build/crc32_file
gcc -std=c11 -Wall -Wextra -Werror -Wconversion -Icommon tests/image_tool.c common/image.c common/crc32.c -o build/host/image_tool
python3 tests/check_crc.py       # 41 checks, 0 failed
python3 tests/diff_c_vs_py.py    # 1,796 checks, 0 failed
python3 tests/check_image.py     # 1,682 checks, 0 failed
python3 -m py_compile tools/*.py
```

On Windows (`BOOT0 = 0`, requires `pyserial`; close PuTTY first):
```powershell
python tools\upload.py COM3 app.bin
python tools\upload.py COM3 app.bin --abort-after 4   # simulate interrupted update
python tools\upload.py COM3 app.bin --bad-crc       # test: a wrong CRC must be refused
```

Flash `build/boot.bin` to `0x08000000` with STM32CubeProgrammer (`BOOT0 = 1`, UART, `COM3`, `57600`, Even parity). Monitor logs in PuTTY (`COM3`, `115200`, 8N1).

## Design limits
- **Single slot, no rollback.** An update overwrites the only app. If it fails, the bootloader stays in recovery and waits for a new upload. The old app is not kept.
- **CRC32 detects accidental damage. It is not security.** There is no signing, encryption or authentication: anyone with UART access can replace the firmware. Readout protection is not enabled.
- **Only the first 64 KB of flash is used**, so it fits every Blue Pill, including ones that carry 128 KB.

## Tested on hardware (Blue Pill, device ID 0x410)
- Bootloader jump with VTOR, app runs (LED).
- Flash driver: erase, program, read back, refusals (25/25).
- CRC32 on the chip matches Python zlib.
- Protocol: PING/ECHO 0..68 bytes, repeated, corrupted, bad length, unknown type, stalled frame (12/12).
- Image check: good image runs; bad CRC and bad magic are refused (milestone 5).
- Upload: interrupted with `--abort-after 4` -> recovery on reset -> full upload OK -> normal boot.
- Upload with a wrong CRC (`--bad-crc`): FINISH is refused with NACK BAD_IMAGE, the update flag stays set, reset enters recovery, and a correct upload then recovers the board.

## Not tested on hardware
- A real power pull during an upload (only simulated with `--abort-after`).
- A bad-magic image under the milestone 6 bootloader (checked on milestone 5 and by the host tests).
- Retry after packet loss on the real wire (damage was injected by Python).
- Flash operations at 72 MHz (tested at 8 MHz), and a Blue Pill with exactly 64 KB.
- Host-side tests cover the image check, CRC and protocol frames only. The BEGIN/DATA/FINISH logic is tested on hardware only.

## Wiring and boot modes
- Adapter RX to `PA9` (board TX), adapter TX to `PA10` (board RX), common GND. In the tested setup the board was powered through the adapter.
- `BOOT0 = 1` + reset: the chip's built-in ROM bootloader is used to flash `boot.bin` (CubeProgrammer, UART, 57600, even parity).
- `BOOT0 = 0` + reset: runs this bootloader, which waits 2 s for a host and then starts the app.

## Notes
- After a successful upload the app starts immediately. The 3 quick flashes happen only on the timed boot path.
- `upload.py` takes the raw `app.bin` and the bootloader writes the header itself. `tools/mkimage.py` builds a ready-made header + firmware image only for flashing with CubeProgrammer at `0x08004000`.
- All hardware results are from one Blue Pill (device ID 0x410, reports 128 KB flash). Only the first 64 KB is used.
