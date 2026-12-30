# Vornado Space Heater Control

An ESPHome device that controls a shed's Vornado heater from Home Assistant. It reads the heater's Display with a camera to stay In Sync, and sends commands over IR. Everything runs locally.

## Status

The firmware is built and runs on the ESP32-S3 CAM: it reads the Display, offers the Heater as one climate entity, and enforces the Earliest On–Latest Off window. The [glossary](GLOSSARY.md) defines these terms, and the [ADRs](docs/adr/) hold the decisions. The region map is tuned on snapshots through the mount. A slide of the camera is realigned on the device; tilt, rotation or a change of distance needs the map re-tuned (see [Re-tuning the region map](#re-tuning-the-region-map)). On every push, CI runs the tests and validates and compiles the firmware.

## Where things live

- **Design decisions:** the [wayfinder map](https://github.com/chrisparsons83/esphome-vornado-space-heater/issues/6) and its closed tickets.
- **Vocabulary:** [`GLOSSARY.md`](GLOSSARY.md).
- **Architecture decisions:** [`docs/adr/`](docs/adr/), including how the Display is read ([ADR 0001](docs/adr/0001-on-device-region-sampling.md)).
- **Mount sketch:** [`docs/mount-sketch.svg`](docs/mount-sketch.svg). The wooden frame, the box on it and the camera's distance from the glass are described there.
- **Firmware:** [`heater-cam.yaml`](heater-cam.yaml), the single ESPHome config.
- **Custom component:** [`components/vornado_heater/`](components/vornado_heater/): the Display decoder, realigner, stabiliser and Heater controller, with their host tests (and a simulated heater) in [`test/`](test/), and the ESPHome code that connects them to the camera, IR and entities.
- **Tuning tools:** [`tools/tuning/`](tools/tuning/), the scripts that capture snapshots over IR and fit the region map to them (see [Re-tuning the region map](#re-tuning-the-region-map)).
- **Bench IR check:** [`bench-ir.yaml`](bench-ir.yaml), `heater-cam.yaml` plus the EK8477 receiver for reading IR codes back. A bench tool, not firmware.
- **Blueprint checklists:** [Morning Check](docs/morning-check-acceptance.md) and [Heater alerts](docs/heater-alerts-acceptance.md), manual acceptance steps to run in Home Assistant.
- **Early build log:** [`PLAN.md`](PLAN.md) (superseded).

## Parts and wiring

- ESP32-S3 CAM (Freenove-style, N8R8: 8 MB quad flash, 8 MB octal PSRAM) with an OV3660 camera
- EK8477 IR transmitter module, which sends the Heater's remote codes. It worked on the bench from about 40 cm away (issue #19), so the fallback, a VSLY5940 IR LED driven through an NPN transistor, was not needed and is not wired
- DHT22 sensor (the Shed Sensor Temperature and Shed Humidity)
- A 5 V USB-C supply
- The mount: a free-standing wooden frame that straddles the Heater, with a black box on top (see the [mount sketch](docs/mount-sketch.svg))

Pins, from [`heater-cam.yaml`](heater-cam.yaml):

| Function | GPIO |
| --- | --- |
| Camera XCLK | 15 |
| Camera SDA / SCL (SCCB) | 4 / 5 |
| Camera D0–D7 | 11, 9, 8, 10, 12, 18, 17, 16 |
| Camera VSYNC / HREF / PCLK | 6 / 7 / 13 |
| EK8477 IR transmitter (DAT) | 14 |
| DHT22 data | 21 |
| Onboard WS2812 RGB LED (held off, so it can't light the Display) | 48 |

Keep off these: 33–37 (octal PSRAM), 19/20 (USB), 43/44 (UART), 38–40 (SD), 0/3/45/46 (strapping).

Wiring notes:

- The EK8477 transmitter's VCC goes to 5 V, and its DAT pin to GPIO14.
- The camera board has no power-down or reset pin, so none is wired.
- Bench only: [`bench-ir.yaml`](bench-ir.yaml) adds the EK8477 receiver, OUT on GPIO1 and VCC on **3.3 V** (not 5 V, because the S3's pins aren't 5 V tolerant).

## Flashing

Install ESPHome 2026.11.3 or later (the config's `min_version`):

```bash
pip install esphome
```

Create the secrets file. It is git-ignored; fill in the WiFi details, an API key and the OTA and web passwords:

```bash
cp secrets.yaml.example secrets.yaml
openssl rand -base64 32   # for api_encryption_key
```

### First flash over USB

The first flash needs the board on USB. On WSL2, pass the USB device through with usbipd-win from Windows. Run the `bind` once, from an admin PowerShell:

```powershell
usbipd list
usbipd bind --busid <BUSID>
usbipd attach --wsl --busid <BUSID>
```

Then, in WSL:

```bash
esphome run heater-cam.yaml   # choose the serial port that appeared
```

Logs come out of the same USB-C port (UART0, through a CH343 bridge), so the same cable shows them.

### Updates over the air

After the first flash, push updates over WiFi:

```bash
esphome run heater-cam.yaml --device heater-cam.local
```

The clock is set by SNTP, and its timezone is that of the computer that builds the firmware. Build it on a machine set to the shed's local time, because Earliest On, Latest Off and the times in Last Problem depend on it.

If WiFi fails, the device opens a fallback hotspot called `heater-cam-fallback`, with a captive portal.

## Using the Heater

Turn the Heater on and off with the **Heater** climate entity in Home Assistant: Off, Heat (with the High Heat or Low Heat preset) and Fan only. Switching the Heater off ends the Morning Check for the day.

While the Display is unreadable, Off still works if the Display is lit: this is a Blind Off. The device waits out a possible Countdown, presses Power once and counts the Off as done once the Display goes dark. At Latest Off the device first waits 90 s, so that a Heater Timer about to run out can do so. It never retries, and it records an abandoned Off in Last Problem if the Display stays lit. Every other command is blocked until the Display can be read.

As an emergency fallback, the device's web server has a raw Power press, `POST /button/Power/press`, which toggles the Heater regardless of its state. Check the snapshot port (`http://<device>:8081/`) first, because pressing it while the Heater is off turns it on. The five raw IR buttons (Power, Mode, +, − and Timer) stay on the web server, but are disabled by default in Home Assistant; use the climate entity there.

## Re-tuning the region map

The region map in [`heater-cam.yaml`](heater-cam.yaml) says where each digit segment, Mode label and edge check sits in the camera frame. A slide of the whole camera is realigned on the device: when the Display is lit and its edges are out, the device finds the Region offset, within about 20 px, that fits, and records it in Last Problem. That also undoes a **Region offset X** or **Y** you set yourself, if it leaves the edges out while the Display is lit. Re-tune the map when the camera tilts or turns, moves closer or further, or is refocused, because the realignment only moves the map as a whole. Until then, a camera moved beyond what the realignment can find makes the Display unreadable: every command is blocked except an Off while the Display is lit (a Blind Off). [ADR 0001](docs/adr/0001-on-device-region-sampling.md) explains why the regions are fixed values, and how a slide is handled. The mount stands on the floor and isn't attached to the Heater, so moving either one moves the Display in the frame.

Each region is `[x, y, width, height, threshold]`, in pixels of the 320 × 240 frame. Backlight patches are judged by brightness. Everything else is judged against the *backlight level*, the mean of the backlight patches, and its threshold is a percentage of it, because the Heater dims its backlight to about half 20 s after the last press. The scripts in [`tools/tuning/`](tools/tuning/) do the measuring; the map itself lives in `tools/tuning/region_map.json`.

1. **Aim.** Open the snapshot port, `http://<device>:8081/`, and move the camera until the whole LCD is in the frame, with a margin on each side if you can. The snapshot is the frame the decoder reads.
2. **Capture.** With the Heater on in Low Heat at 68 and no Heater Timer, run `tools/tuning/capture.sh secrets.yaml snapshots heater-cam.local`. It steps the Heater through every state over IR and takes each one bright and dimmed, then the Countdown and the blank Display, and leaves the Heater as it found it.
3. **Convert.** Turn the snapshots into fixtures: `uv run --with pillow python tools/tuning/to_pgm.py snapshots/low_heat_68_dim.jpg test/fixtures/low_heat_68_dim.pgm ...`. Name the fixtures as [`test/fixtures/README.md`](test/fixtures/README.md) does, and pick Countdown frames that show as many different digits as the capture caught, with 1 among them if it can be found before the backlight fades.
4. **Write down what each shows.** In a truth file, give each fixture's Display Temperature, Set Temperature (or FA), Mode and Heater Timer, read off the snapshot by eye (the Display Temperature changes as the shed warms). The format is in `fit.py`.
5. **Move the map.** If the camera moved, shift the regions in `region_map.json` roughly onto the new snapshots first: `fit.py` only searches 3 px around each one. Place the three alignment strips 1 px wide just outside the LCD's left, top and bottom edges, and the `left_edge` strip just inside the left edge, so that each reads the same with the camera 2 px off and different at 3 px.
6. **Fit.** Run `python3 tools/tuning/fit.py tools/tuning/region_map.json tools/tuning/truth.json test/fixtures --fit tools/tuning/region_map.json`. It re-centres each segment for the camera being up to 2 px off and sets every threshold midway between dark and unlit. Check the margins it reports: a segment's should be well above 10, and a Mode label's about 5–10 is as good as they get.
7. **Render.** Run `python3 tools/tuning/render.py tools/tuning/region_map.json`. It writes the map into `heater-cam.yaml` and `test/mount_region_map.h`.
8. **Test.** Run `make test`. Update the expected readings at the top of `test/test_display_decoder.cpp` to match the truth file. The knock tests check that no slide of the camera reads a wrong value.
9. **Push.** Run `esphome run heater-cam.yaml --device heater-cam.local`. Then set **Region offset X** and **Y** to 0 in Home Assistant: the snapshots show the camera as it now sits, so the slide is already in the map.
10. **Check.** For each state, compare the Display with **Display lit**, **Display readable**, **Display Temperature** and **Heater Timer** on the device (and the Set Temperature and Mode on the climate entity), and with **Last Problem** after a command.
11. **Keep it.** Commit the fixtures, `region_map.json`, `heater-cam.yaml` and `test/mount_region_map.h` together.

The camera runs at fixed exposure and gain (`aec_value`, `agc_value` and `contrast` in `heater-cam.yaml`). If they change, re-tune: the bright Display should stay well below `glare` (235) and the dimmed one well above the backlight thresholds.

## Host tests

The Display decoder, realigner, stabiliser and Heater controller are plain C++ with no ESPHome dependency. Their tests run on the host:

```bash
make test    # needs make and g++; builds build/host_tests with -Werror, then runs it
make clean   # removes build/
```

CI runs `make test` on every push.

## Home Assistant blueprints

Both blueprints need Home Assistant 2026.11 or later.

Import each one from Settings > Automations & scenes > Blueprints > Import blueprint:

- Morning Check: `https://github.com/chrisparsons83/esphome-vornado-space-heater/blob/main/blueprints/automation/morning_check.yaml`
- Heater alerts: `https://github.com/chrisparsons83/esphome-vornado-space-heater/blob/main/blueprints/automation/heater_alerts.yaml`

### Morning Check

The Morning Check's temperatures are in °F, so Home Assistant should use the US customary unit system.

1. Create a **Heater on today** helper under Settings > Devices & services > Helpers > Create helper > History stats. Set Entity to the Heater climate entity, State to `heat` and `fan_only`, Type to count, Start to `{{ today_at() }}`, and End to `{{ now() }}`. The blueprint can't read the Heater's history itself, so it needs this helper.
2. Create an automation from the blueprint. Its inputs are:

   - **Heater**, the climate entity
   - **Shed Sensor Temperature**, the sensor
   - **Heater on today**, the helper from step 1
   - **Check Point 1–3**, each a time and a threshold in °F. A blank time disables that Check Point. The defaults are 07:00 below 40 °F and 08:00 below 50 °F, and Check Point 3 is blank (its threshold is 60 °F once you set a time)
   - **Turn-on preset**, High Heat (the default) or Low Heat
   - **Set Temperature (°F)**, 68 by default
   - **Days of the week**, Monday to Friday by default

3. Run the [Morning Check checklist](docs/morning-check-acceptance.md).

### Heater alerts

Create an automation from the blueprint. Its inputs are:

- **Notify target**, for example `notify.mobile_app_your_phone`
- **Heater**, the climate entity
- **Display readable**, the binary sensor
- **Last Problem**, the text sensor
- **Offline delay**, 10 minutes by default

It is separate from the Morning Check, so you can use either on its own. Run the [Heater alerts checklist](docs/heater-alerts-acceptance.md).

## Last Problem messages

Last Problem holds one short line: what happened and when, as `(HH:MM)`, or `(time unknown)` until the clock is synced. The Heater alerts blueprint matches on its wording. The [glossary](GLOSSARY.md) defines the four kinds of failure; a realignment is recorded here too, though it isn't one. Here is what each message means:

| Message | Kind | Meaning |
| --- | --- | --- |
| `Turn-on abandoned: <reason>` (also `Turn-off`, `Mode change`, `Temperature change`) | abandoned | The command gave up part-way. The reason is `Power not confirmed`, `Mode not confirmed` or `Set Temperature not confirmed` (the press never showed on the Display), `Display changed at the Heater`, `Display not read`, or `Display stayed lit after the press` (a Blind Off). |
| `Turn-on refused: <reason>` | refused | The Heater was not turned on. The reason is `Clock not synced`, `before Earliest On`, `after Latest Off`, or `less than 1 h before Latest Off` (no whole hour left for the Heater Timer). |
| `Preset refused: Heater is off` (or `in Fan Only`), or `Temperature change refused: ...` | refused | A preset or temperature needs the Heater in High Heat or Low Heat, so it was refused while the Heater was off or in Fan Only. |
| `Command blocked: Display unreadable` | blocked | Nothing was sent, because the Display can't be read, other than a Blind Off. The **Display readable** sensor shows it. |
| `Realigned: offset +X, −Y` | not a failure | The camera had slid, and the device moved the Region offset to match. The alerts blueprint doesn't notify. |
| `Turned off: Heater Timer could not be set` | turned off | The controller couldn't set the Heater Timer, so it switched the Heater off. |
| `Turned off: turned on at the Heater outside the window` | turned off | Someone turned the Heater on at the Heater itself outside the Earliest On–Latest Off window, so the controller switched it off. |
| `Turned off: found on outside the window after a restart` | turned off | The Heater was on outside the window when the controller started, so it was switched off. |

Switching the Heater off at Latest Off writes no Last Problem, unless a Blind Off there is abandoned.
