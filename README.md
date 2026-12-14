# Vornado Space Heater Control

An ESPHome device that controls a shed's Vornado heater from Home Assistant. It reads the heater's Display with a camera to stay In Sync, and sends commands over IR. Everything runs locally.

## Status

The design is decided and the build is under way. The firmware targets the ESP32-S3 CAM and covers connectivity, the camera stream, the DHT22 and untested raw IR buttons. It hasn't been flashed to the new board yet, and it doesn't read the Display yet. CI validates and compiles it on every push.

## Where things live

- **Design decisions:** the [wayfinder map](https://github.com/chrisparsons83/esphome-vornado-space-heater/issues/6) and its closed tickets.
- **Vocabulary:** [`GLOSSARY.md`](GLOSSARY.md).
- **Architecture decisions:** [`docs/adr/`](docs/adr/).
- **Mount sketch:** [`docs/mount-sketch.svg`](docs/mount-sketch.svg).
- **Firmware:** [`heater-cam.yaml`](heater-cam.yaml), the single ESPHome config.
- **Early build log:** [`PLAN.md`](PLAN.md) (superseded).

## Setup

```bash
pip install esphome
cp secrets.yaml.example secrets.yaml   # fill in; generate the API key with: openssl rand -base64 32
esphome run heater-cam.yaml            # USB the first time, then OTA
```
