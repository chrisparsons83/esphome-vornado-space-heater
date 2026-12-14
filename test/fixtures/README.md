# Display fixtures

320x200 grayscale crops of the LCD, made from the phone photos on [Photograph the heater Display in each state](https://github.com/chrisparsons83/esphome-vornado-space-heater/issues/9). Each photo was turned upright, perspective-corrected to the LCD's four corners, converted to luma and shifted a few pixels to line up with the others, as a rigid mount would. The blank Display has no corners to find, so its crop reuses the framing of a lit one.

They stand in until there are snapshots through the mount.

| Fixture | Display Temperature | Set | Mode | Timer | Note |
| --- | --- | --- | --- | --- | --- |
| `off` | | | | | blank Display |
| `low_heat_set_68` | 67 | 68 | Low Heat | | |
| `low_heat_set_68_timer_10` | 69 | 68 | Low Heat | 10 | glare hides a timer segment |
| `high_heat_timer_10` | 69 | 68 | High Heat | 10 | glare hides a timer segment |
| `fan_only_timer_10` | 69 | FA | Fan Only | 10 | glare hides a timer segment |
| `low_heat_set_72_timer_10` | 69 | 72 | Low Heat | 10 | |
| `low_heat_set_72` | 71 | 72 | Low Heat | | |

**Missing: the off countdown.** The photo posted as the countdown is the same file as the "raised to 72" photo, so what the Display shows while counting down is still unknown and untested.
