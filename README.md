# Vornado Space Heater Control

An ESPHome device that controls a shed's Vornado heater from Home Assistant. It reads the heater's Display with a camera to stay In Sync, and sends commands over IR. Everything runs locally.

## Status

The design is decided and the build is under way. The firmware targets the ESP32-S3 CAM and covers connectivity, the camera stream, the DHT22 and the raw IR buttons. It has been brought up on the new board on a breadboard, with every IR button checked on the heater. It now reads the Display about once a second and publishes Display lit, Display readable, Display Temperature and Heater Timer. It also offers the heater as one climate entity (off / heat / fan_only, High Heat and Low Heat presets, 60–90 °F), reaching each target by pressing the IR buttons and checking the Display, with Last Problem saying why a command didn't work. Every remote turn-on sets the Heater Timer to the whole hours left until Latest Off, as does a turn-on at the heater unless someone has set a timer there, and the device switches the heater off outside the Earliest On–Latest Off window (two time entities, adjustable from HA). While the Display is unreadable it blocks every command (and its own Off at Latest Off), keeps the last state it read and reports the Shed Sensor Temperature. The region map and camera window are still provisional, measured on phone photos, so the readings and the climate entity mean nothing until they're tuned through the mount. On every push, CI runs the tests and validates and compiles the firmware.

## Where things live

- **Design decisions:** the [wayfinder map](https://github.com/chrisparsons83/esphome-vornado-space-heater/issues/6) and its closed tickets.
- **Vocabulary:** [`GLOSSARY.md`](GLOSSARY.md).
- **Architecture decisions:** [`docs/adr/`](docs/adr/).
- **Mount sketch:** [`docs/mount-sketch.svg`](docs/mount-sketch.svg).
- **Firmware:** [`heater-cam.yaml`](heater-cam.yaml), the single ESPHome config.
- **Custom component:** [`components/vornado_heater/`](components/vornado_heater/): the Display decoder, stabiliser and Heater controller, with their host tests (and a simulated heater) in [`test/`](test/), and the ESPHome code that connects them to the camera, IR and entities. The region map is in `heater-cam.yaml`.
- **Bench IR check:** [`bench-ir.yaml`](bench-ir.yaml), `heater-cam.yaml` plus the EK8477 receiver for reading IR codes back. A bench tool, not firmware.
- **Early build log:** [`PLAN.md`](PLAN.md) (superseded).

## Host tests

```bash
make test   # needs make and g++
```

## Setup

The climate entity reports in °F, which Home Assistant needs 2026.11 or later to understand.

```bash
pip install esphome
cp secrets.yaml.example secrets.yaml   # fill in; generate the API key with: openssl rand -base64 32
esphome run heater-cam.yaml            # USB the first time, then OTA
```
