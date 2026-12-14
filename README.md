# Vornado Space Heater Control

An ESPHome device that controls a shed's Vornado heater from Home Assistant. It reads the heater's Display with a camera to stay In Sync, and sends commands over IR. Everything runs locally.

## Status

The design is decided and the build is under way. The firmware targets the ESP32-S3 CAM and covers connectivity, the camera stream, the DHT22 and the raw IR buttons. It has been brought up on the new board on a breadboard, with every IR button checked on the heater, but it doesn't read the Display yet. The Display decoder is written and tested on a computer against phone photos; it isn't wired into the firmware yet. CI runs the tests, then validates and compiles the firmware, on every push.

## Where things live

- **Design decisions:** the [wayfinder map](https://github.com/chrisparsons83/esphome-vornado-space-heater/issues/6) and its closed tickets.
- **Vocabulary:** [`GLOSSARY.md`](GLOSSARY.md).
- **Architecture decisions:** [`docs/adr/`](docs/adr/).
- **Mount sketch:** [`docs/mount-sketch.svg`](docs/mount-sketch.svg).
- **Firmware:** [`heater-cam.yaml`](heater-cam.yaml), the single ESPHome config.
- **Display decoder:** [`components/vornado_heater/`](components/vornado_heater/), with its host tests in [`test/`](test/).
- **Bench IR check:** [`bench-ir.yaml`](bench-ir.yaml), `heater-cam.yaml` plus the EK8477 receiver for reading IR codes back. A bench tool, not firmware.
- **Early build log:** [`PLAN.md`](PLAN.md) (superseded).

## Host tests

```bash
make test   # needs make and g++
```

## Setup

```bash
pip install esphome
cp secrets.yaml.example secrets.yaml   # fill in; generate the API key with: openssl rand -base64 32
esphome run heater-cam.yaml            # USB the first time, then OTA
```
