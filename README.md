# Vornado Space Heater Control

An ESPHome device that controls a shed's Vornado heater from Home Assistant. It reads the heater's Display with a camera to stay In Sync, and sends commands over IR. Everything runs locally.

## Status

The design is decided and the build is under way. The firmware targets the ESP32-S3 CAM and covers connectivity, the camera stream, the DHT22 and the raw IR buttons. It has been brought up on the new board on a breadboard, with every IR button checked on the heater. It now reads the Display about once a second and publishes Display lit, Display readable, Display Temperature and Heater Timer. It also offers the heater as one climate entity (off / heat / fan_only, High Heat and Low Heat presets, 60–90 °F), reaching each target by pressing the IR buttons and checking the Display, with Last Problem saying why a command didn't work. Every remote turn-on sets the Heater Timer to the whole hours left until Latest Off, as does a turn-on at the heater unless someone has set a timer there, and the device switches the heater off outside the Earliest On–Latest Off window (two time entities, adjustable from HA). While the Display is unreadable it blocks every command (and its own Off at Latest Off), keeps the last state it read and reports the Shed Sensor Temperature. The region map and camera window are still provisional, measured on phone photos, so the readings and the climate entity mean nothing until they're tuned through the mount. On every push, CI runs the tests and validates and compiles the firmware.

## Where things live

- **Design decisions:** the [wayfinder map](https://github.com/chrisparsons83/esphome-vornado-space-heater/issues/6) and its closed tickets.
- **Vocabulary:** [`GLOSSARY.md`](GLOSSARY.md).
- **Architecture decisions:** [`docs/adr/`](docs/adr/), including how the Display is read ([ADR 0001](docs/adr/0001-on-device-region-sampling.md)).
- **Mount sketch:** [`docs/mount-sketch.svg`](docs/mount-sketch.svg). The camera, glare roof, roof box, IR bracket and DHT22 clip are all described there.
- **Firmware:** [`heater-cam.yaml`](heater-cam.yaml), the single ESPHome config.
- **Custom component:** [`components/vornado_heater/`](components/vornado_heater/): the Display decoder, stabiliser and Heater controller, with their host tests (and a simulated heater) in [`test/`](test/), and the ESPHome code that connects them to the camera, IR and entities.
- **Bench IR check:** [`bench-ir.yaml`](bench-ir.yaml), `heater-cam.yaml` plus the EK8477 receiver for reading IR codes back. A bench tool, not firmware.
- **Blueprint checklists:** [Morning Check](docs/morning-check-acceptance.md) and [Heater alerts](docs/heater-alerts-acceptance.md), manual acceptance steps to run in Home Assistant.
- **Early build log:** [`PLAN.md`](PLAN.md) (superseded).

## Parts and wiring

- ESP32-S3 CAM (Freenove-style, N8R8: 8 MB quad flash, 8 MB octal PSRAM) with an OV3660 camera
- EK8477 IR transmitter module, which sends the Heater's remote codes. It worked from about 40 cm away (issue #19), so the fallback, a VSLY5940 IR LED driven through an NPN transistor, was not needed and is not wired
- DHT22 sensor, clipped to the Heater body (the Shed Sensor Temperature and Shed Humidity)
- A 5 V USB-C supply
- The mount and roof box: see the [mount sketch](docs/mount-sketch.svg)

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

## Re-tuning the region map

The region map in [`heater-cam.yaml`](heater-cam.yaml) is provisional: it was measured on phone photos (`test/phone_photo_region_map.h`). It has to be re-measured through the mount whenever the camera moves or is refocused, and the readings can't be trusted until it is. [ADR 0001](docs/adr/0001-on-device-region-sampling.md) explains why the regions are fixed values.

Each region is `[x, y, width, height, threshold]`, in pixels of the decoded frame.

1. **Aim.** Set the camera `window` to the whole picture, `offset_x: 0`, `offset_y: 0`, `width: 320`, `height: 240`, and push it by OTA.
2. **Pick the crop.** Choose the window that keeps the LCD and the Mode labels, keeps 4:3 and is at least 100 × 75. Set it, then push it by OTA.
3. **Snapshot.** Open the snapshot port in a browser: `http://<device>:8081/`. The snapshot is the frame the decoder reads, so measure the regions on it. The coordinates change when the window does, so take this snapshot with the final window in place.
4. **Measure.** From the snapshot, update each `[x, y, width, height]` in `heater-cam.yaml`: every digit segment, Mode label, backlight patch and alignment mark.
5. **Set thresholds.** A digit segment or Mode label reads as on when its mean brightness is *below* its threshold, so put the threshold between a lit segment and an unlit one. A backlight patch reads as lit when it is *at or above* its threshold. `blank_ceiling` must sit above every backlight patch of a blank Display. The two alignment marks follow the same rule as the segments, dark below the threshold, and a moved camera shows up as them not reading dark, so the Display reads as unreadable. A digit segment, Mode label or alignment mark at or above `glare` is washed out, and the Display reads as unreadable too. Backlight patches are not checked against `glare`.
6. **Push.** Run `esphome run heater-cam.yaml --device heater-cam.local`.
7. **Check.** For each state, compare the Display with **Display lit**, **Display readable**, **Display Temperature** and **Heater Timer** on the device, and with **Last Problem** after a command.
8. **Keep it.** Commit the snapshots and the final region map. The host tests still read the phone-photo fixtures (see [`test/fixtures/README.md`](test/fixtures/README.md)), so they have to be switched to the mount snapshots as well.

## Host tests

The Display decoder, stabiliser and Heater controller are plain C++ with no ESPHome dependency. Their tests run on the host:

```bash
make test    # needs make and g++; builds build/host_tests with -Werror, then runs it
make clean   # removes build/
```

CI runs `make test` on every push.

## Home Assistant blueprints

Both blueprints need Home Assistant 2026.11 or later. Their temperatures are in °F, so Home Assistant should use the US customary unit system.

Import each one from Settings > Automations & scenes > Blueprints > Import blueprint:

- Morning Check: `https://github.com/chrisparsons83/esphome-vornado-space-heater/blob/main/blueprints/automation/morning_check.yaml`
- Heater alerts: `https://github.com/chrisparsons83/esphome-vornado-space-heater/blob/main/blueprints/automation/heater_alerts.yaml`

### Morning Check

1. Create a **Heater on today** helper under Settings > Devices & services > Helpers > Create helper > History stats. Set Entity to the Heater climate entity, State to `heat` and `fan_only`, Type to count, Start to `{{ today_at() }}`, and End to `{{ now() }}`. The blueprint can't read the Heater's history itself, so it needs this helper.
2. Create an automation from the blueprint. Its inputs are:

   - **Heater**, the climate entity
   - **Shed Sensor Temperature**, the sensor
   - **Heater on today**, the helper from step 1
   - **Check Point 1–3**, each a time and a threshold in °F. A blank time disables that Check Point. The defaults are 07:00 below 40 °F and 08:00 below 50 °F, and Check Point 3 is blank (its threshold is 60 °F once you set a time)
   - **Turn-on preset**, High Heat (the default) or Low Heat
   - **Set Temperature (°F)**, 68 by default
   - **Days of the week**, every day by default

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

Last Problem holds one short line: what happened and when, as `(HH:MM)`, or `(time unknown)` until the clock is synced. The Heater alerts blueprint matches on its wording. The [glossary](GLOSSARY.md) defines the four kinds of problem. Here is what each message means:

| Message | Kind | Meaning |
| --- | --- | --- |
| `Turn-on abandoned: <reason>` (also `Turn-off`, `Mode change`, `Temperature change`) | abandoned | The command gave up part-way. The reason is `Power not confirmed`, `Mode not confirmed` or `Set Temperature not confirmed` (the press never showed on the Display), `Display changed at the Heater`, or `Display not read`. |
| `Turn-on refused: <reason>` | refused | The Heater was not turned on. The reason is `Clock not synced`, `before Earliest On`, `after Latest Off`, or `less than 1 h before Latest Off` (no whole hour left for the Heater Timer). |
| `Preset refused: Heater is off` (or `in Fan Only`), or `Temperature change refused: ...` | refused | A preset or temperature needs the Heater in heat, so it was refused while the Heater was off or in Fan Only. |
| `Command blocked: Display unreadable` | blocked | Nothing was sent, because the Display can't be read. The **Display readable** sensor shows it. |
| `Turned off: Heater Timer could not be set` | turned off | The controller couldn't set the Heater Timer, so it switched the Heater off. |
| `Turned off: turned on at the Heater outside the window` | turned off | Someone turned the Heater on at the Heater itself outside the Earliest On–Latest Off window, so the controller switched it off. |
| `Turned off: found on outside the window after a restart` | turned off | The Heater was on outside the window when the controller started, so it was switched off. |

The Off at Latest Off writes no Last Problem.
