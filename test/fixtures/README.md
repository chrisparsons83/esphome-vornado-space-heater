# Display fixtures

Snapshots through the mount, taken by `tools/tuning/capture.sh`. Each `.pgm` is the 320 × 240 grayscale frame the decoder reads, converted from the `.jpg` beside it by `tools/tuning/to_pgm.py` with the device's own luma. The `.jpg`s are there to look at.

`bright` was taken within 20 s of a press, `dim` after the Heater had dimmed its backlight to about half. The Display Temperature is whatever the shed was at the time. The same expectations are in `tools/tuning/truth.json`, for `fit.py`, and at the top of `test_display_decoder.cpp`.

| Fixture | Display Temperature | Set | Mode | Timer |
| --- | --- | --- | --- | --- |
| `low_heat_68_bright`, `_dim` | 66 | 68 | Low Heat | |
| `high_heat_68_bright` | 67 | 68 | High Heat | |
| `high_heat_68_dim` | 68 | 68 | High Heat | |
| `fan_only_bright` | 68 | FA | Fan Only | |
| `fan_only_dim` | 66 | FA | Fan Only | |
| `low_heat_72_bright` | 65 | 72 | Low Heat | |
| `low_heat_72_dim` | 66 | 72 | Low Heat | |
| `low_heat_68_timer_3_bright`, `_dim` | 67 | 68 | Low Heat | 3 |
| `low_heat_68_timer_10_bright`, `_dim` | 68 | 68 | Low Heat | 10 |
| `low_heat_68_timer_12_bright`, `_dim` | 67 | 68 | Low Heat | 12 |
| `high_heat_68_timer_12_bright` | 67 | 68 | High Heat | 12 |
| `high_heat_68_timer_12_dim` | 69 | 68 | High Heat | 12 |
| `high_heat_75_timer_2_bright`, `_dim` | 70 | 75 | High Heat | 2 |
| `countdown_7`, `_5`, `_4`, `_3`, `_2`, `_1` | | | | |
| `countdown_fading` | | | | |
| `off` | | | | |

The `countdown_` frames show only that digit, in the ones place of the Display Temperature, after an Off. `countdown_fading` caught the 1 as the backlight went out: the bottom of the frame was read after the top, so it's darker, and it must read as the Countdown or not at all. It is kept from an earlier capture, with the camera a few px away, as later ones haven't caught such a frame. `off` is the blank Display.
