# ESP32-CAM Heater Controller - Build Plan

> **Superseded.** This is the early AI-Thinker build log. The design is now set by the closed [wayfinder map](https://github.com/chrisparsons83/esphome-vornado-space-heater/issues/6) (ESP32-S3 CAM, on-device Display reading, climate entity). The spec built from that map replaces the phases below. Kept for history and the Phase 1–2 findings.

## Overview
Building an ESP32-CAM based controller for a Vornado space heater with camera monitoring and IR control.

**Config file:** `heater-cam.yaml`

---

## Context & Background

### Hardware
- **Board:** ESP32-CAM AI-Thinker with OV2640 camera
- **MAC Address:** D4:E9:F4:A1:71:EC
- **Power:** 5V/2A recommended (ESP32-CAM is power hungry)

### GPIO Assignments
| GPIO | Function | Notes |
|------|----------|-------|
| 0 | Camera XCLK | Also boot mode pin |
| 4 | Flash LED | Directly connected, very bright |
| 5, 18, 19, 21, 36, 39, 34, 35 | Camera data | D0-D7 |
| 14 | IR Transmitter | Available for our use |
| 22 | Camera PCLK | |
| 23 | Camera HREF | |
| 25 | Camera VSYNC | |
| 26 | Camera SDA | I2C |
| 27 | Camera SCL | I2C |
| 32 | Camera PWDN | Power down |
| 33 | Status LED | Active LOW (inverted) |

### Troubleshooting History (2026-02-01)
1. **Initial problem:** Device wouldn't connect to WiFi after reset
2. **Verified hardware works:** Flashed simple WiFi test sketch via Arduino IDE - connected successfully
3. **Identified issue:** Device was running ESPHome web installer firmware (no API encryption), but Home Assistant was trying to connect with encryption
4. **Solution:** Build fresh config from scratch with API encryption enabled

### Current Device State
- Device has ESPHome web firmware installed
- WiFi working - connects to "Sploots and Reboots" network
- IP address: 192.168.68.62 (may change with DHCP)
- Ready to flash new custom config via USB or OTA

### Files Reference
- `heater-cam.yaml` - The canonical config (includes the captured IR Pronto codes)
- `secrets.yaml` - WiFi credentials, API key, passwords

---

## Phase 1: Basic Connectivity
- [x] Create new config file `heater-cam.yaml`
- [x] ESPHome basics (name: `heater-cam`, board: `esp32cam`)
- [x] WiFi configuration with fallback AP
- [x] API with encryption
- [x] OTA updates
- [x] Status LED on GPIO33
- [x] Captive portal

**Test criteria:**
- [x] Device flashes successfully (OTA worked)
- [x] Connects to WiFi and gets IP (192.168.68.62)
- [x] Discoverable in Home Assistant (API connected with encryption)
- [x] Status LED configured

**Commit:** `feat: add basic ESP32-CAM config with connectivity`

---

## Phase 2: Camera
- [x] OV2640 camera configuration (AI-Thinker pinout)
- [x] Camera web server for streaming (port 8080)
- [x] Snapshot endpoint (port 8081)
- [x] Web server with authentication

**Test criteria:**
- [x] View live stream at `http://<device-ip>:8080`
- [ ] Take snapshot at `http://<device-ip>:8081`
- [ ] Camera entity appears in Home Assistant

**Commit:** `feat: add camera streaming support`

---

## Phase 3: IR Heater Controls
- [ ] Remote transmitter on GPIO14
- [ ] Power button (toggle on/off)
- [ ] Temperature Up button
- [ ] Temperature Down button
- [ ] Fan Speed button (cycles Low/Medium/High)
- [ ] Timer button (cycles 1hr/2hr/4hr/8hr/Off)

**Test criteria:**
- Press button in Home Assistant
- IR LED transmits (can verify with phone camera)
- Heater responds to commands

**Commit:** `feat: add IR heater controls`

---

## Phase 4: Diagnostics & Polish
- [ ] WiFi signal strength sensor
- [ ] ESP32 internal temperature sensor
- [ ] Connection status binary sensor
- [ ] WiFi info text sensors (IP, SSID, MAC)
- [ ] ESPHome version text sensor
- [ ] Home Assistant time sync
- [ ] Restart button

**Test criteria:**
- All sensors reporting values in Home Assistant
- Can restart device from HA

**Commit:** `feat: add diagnostic sensors and finalize config`

---

## Phase 5: OCR for Heater Display
- [ ] Optimize camera resolution/quality for text readability
- [ ] Research OCR options (HA integration, external API, on-device)
- [ ] Implement OCR processing
- [ ] Create sensors for parsed display values (temperature, mode, timer, etc.)
- [ ] Test accuracy and reliability

**Test criteria:**
- Camera can clearly capture heater display text
- OCR correctly reads display values
- Values exposed as Home Assistant sensors

**Commit:** `feat: add OCR reading for heater display`

---

## Progress Log

| Phase | Status | Date | Notes |
|-------|--------|------|-------|
| 1 | Complete | 2026-02-01 | OTA works, API encrypted, HA connected |
| 2 | Complete | 2026-02-01 | Stream working at :8080, VGA quality |
| 3 | Written, untested | | IR buttons in `heater-cam.yaml` |
| 4 | Not started | | |
| 5 | Not started | | |

---

## Reference
- IR codes source: `heater-cam.yaml`
- Secrets file: `secrets.yaml`
