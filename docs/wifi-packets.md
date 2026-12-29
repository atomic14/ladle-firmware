# Wi-Fi packet headers (`WPKT`)

ESP-SDR runs the ESP32-C5's Wi-Fi receiver in promiscuous mode and ignores what it decodes. `WPKT` hands over the headers.
Snapshot captures (`CAP*`, `CAPT*`) are unaffected. The `CAPS` token is `WPKT`.

`WPKT ON` takes 8 KB of memory until `WPKT OFF`. The continuous modes (`CSPEC`, `STREAM`, `GFSK`) then use half-size buffers,
4096 words instead of 8192. In 3 second runs `CSPEC` at 20 MS/s covered 44 % of the time instead of 46 %, and `GFSK` caught
38 and 40 packets instead of 57 and 63, although the traffic wasn't the same. Turn `WPKT` off when you don't need it.

| Command | Reply |
|---|---|
| `WPKT ON [<mask>]` | `OK`. Mask: 1 management, 2 control, 4 data. Default 7 |
| `WPKT?` | `WPKT <packets> <bytes> <crc32> <lost>`, then the records, oldest first |
| `WPKT OFF` | `OK` |

The board keeps 4096 bytes of records. Ask at least every 50 ms on a busy channel; `lost` counts what didn't fit.

Record, little endian, 20 bytes and then the header:

| Offset | Type | Meaning |
|---|---|---|
| 0 | u8 | size of the record |
| 1 | u8 | 0 management, 1 control, 2 data, 3 other |
| 2 | i8 | signal, dBm |
| 3 | i8 | noise floor as the driver reports it |
| 4 | u8 | rate code |
| 5 | u8 | format: 0 is 802.11b, 1 is 802.11a/g, 2 is n, 3 is ac, 4 to 7 are ax |
| 6 | u8 | channel the driver believes it is on. Wrong after `FREQ`; use the frequency you set |
| 7 | u8 | receive state, 0 is good |
| 8 | u16 | packet length on air, bytes |
| 10 | u16 | 0 |
| 12 | u32 | start of the packet, µs, Wi-Fi clock |
| 16 | u32 | when the driver delivered it, µs, low 32 bits of `TIME?` |

What follows is the MAC header only, plus the network name for beacons and probe responses. `tests/test_wifi_packets.py` checks this.

## Measured

Two Seeed XIAO ESP32-C5 boards, `CAPT16 4096 0` captures over USB.

- Channel 6: 100 packets/s during 70 captures/s, and 100 to 108 without captures. None lost.
- Channel 124: 492 packets/s during 70 captures/s, 366 without. None lost. Traffic varies, so the difference means little.
- Both boards on channel 6: 580 packets heard by both, 31 and 47 by only one.
- Timing: take the smallest value of delivery time − packet time − airtime. That maps the Wi-Fi clock to the clock of `CAPT16`, 28 µs late.
  On channel 124, burst edges then agree with packet times to about 1 to 2 µs.

## Limits

- Only packets on the channel you are tuned to, with `FREQ` at its centre.
- The chip can't decode 80 MHz wide or multi-antenna packets. On a busy 5 GHz network most of what arrives is control packets.
- Addresses belong to people nearby. Some countries restrict finding out who sent or received messages not meant for you.
