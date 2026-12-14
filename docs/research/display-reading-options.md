# Research: local options for reading the heater Display from a camera

Resolves issue #8 (part of map #6). Researched 2026-12-13. This lays out the trade-offs. The choice belongs to issue #10.

## Question

What fully local (no-cloud) ways can turn camera images of the heater **Display** into **Heater State** values in Home Assistant? The Display is a backlit segment LCD with large Room Temperature digits, a smaller Set Temperature and Heater Timer line, and heat-level icons. It is blank when the Heater is off. HA needs a refresh every few seconds to a minute to stay **In Sync**.

The current hardware is an AI-Thinker ESP32-CAM (OV2640, 4 MB PSRAM) running ESPHome, which also sends IR on GPIO14 (`PLAN.md`).

## What the Display needs from a reader

These are the parts of the Display any option has to handle:

1. **Blank vs lit.** A blank Display means the Heater is off. This is the most important signal, and the easiest one: it is a brightness check over the Display area.
2. **Two or three digit rows**: large Room Temperature, plus the smaller Set Temperature and Heater Timer. Most seven-segment tools read **one row per crop**, so each row needs its own crop.
3. **Icons** (heat level, timer indicators). These are not digits. Classic seven-segment OCR does not read them. They need either an on/off check on a fixed region, a classifier, or a general vision model.

Since the camera is fixed relative to the Display, every region is at a known pixel position. That makes **fixed-ROI segment sampling** possible: check whether each known segment or icon region is lit. That is a more robust approach than general OCR (see option 7).

---

## 1. AI-on-the-edge-device (jomjol)

Standalone firmware (not ESPHome) for ESP32-CAM. It reads meters with TFLite models.

- **Status:** Active. v16.1.0 released 2026-01-11, and the repo was pushed 2026-12-04 ([releases](https://github.com/jomjol/AI-on-the-edge-device/releases)).
- **Hardware:** ESP32-CAM with OV2640 and **at least 4 MB PSRAM**. An **SD card is required**, wired in 1-wire mode. ESP32-S3-EYE is listed as "NOT OKAY" ([Hardware Compatibility](https://jomjol.github.io/AI-on-the-edge-device-docs/Hardware-Compatibility/)).
- **Digit accuracy:** It has three digit-model families: `dig-class11` (0–9 plus "N" for not-a-number), `dig-class100` and `dig-cont`. The docs say `dig-class11` is "well suited for LCD digits" ([Choosing the Model](https://jomjol.github.io/AI-on-the-edge-device-docs/Choosing-the-Model/), [Neural Network Types](https://github.com/jomjol/AI-on-the-edge-device-docs/blob/main/docs/Neural-Network-Types.md)). You can define several independent "Numbers" (number sequences), so Room Temperature and Set Temperature could be separate values ([ROI Configuration](https://github.com/jomjol/AI-on-the-edge-device-docs/blob/main/docs/ROI-Configuration.md)).
- **Icons:** No icon or symbol detection is documented. A blank Display would likely come back as "N" or an error, which could be read as "off". That is an inference, not something the docs state.
- **Fit problems:** It is built for meters whose values only go up. Its post-processing (PreValue, MaxRate, negative-rate checks) has to be relaxed for a temperature that goes up and down ([FAQs](https://github.com/jomjol/AI-on-the-edge-device-docs/blob/main/docs/FAQs.md)).
- **Latency:** `AutoTimer/Interval` is set **in minutes**, default 5 ([param doc](https://github.com/jomjol/AI-on-the-edge-device/blob/main/param-docs/parameter-pages/AutoTimer/Interval.md)). The FAQ calls about 3 minutes "the lowest it can be". A round can also be started on demand with MQTT `ctrl/flow_start` or REST `flow_start` ([MQTT API](https://github.com/jomjol/AI-on-the-edge-device-docs/blob/main/docs/MQTT-API.md)). **Unverified:** how long one round takes on ESP32-CAM, so whether a refresh under a minute is reachable.
- **HA integration:** MQTT with HA Discovery (since >12.0.1), or REST polling of `/json` ([HA integration](https://jomjol.github.io/AI-on-the-edge-device-docs/Integration-Home-Assistant/)).
- **IR on the same device: No, in practice.** The only GPIOs it exposes are IO0, IO1, IO3, IO4, IO12 and IO13, as plain input, output or PWM (and WS281x on IO12) ([GPIO param pages](https://github.com/jomjol/AI-on-the-edge-device/tree/main/param-docs/parameter-pages/GPIO)). It has no IR or remote-code transmitter. GPIO14 is the SD-card clock in 1-wire mode, so the current IR pin is taken. IR would need a **second device**.
- **Maintenance:** Low per-device effort once it is tuned, but it is a separate firmware outside ESPHome.

## 2. ESPHome on ESP32 / ESP32-S3

### 2a. Stock ESPHome: snapshot only

- ESPHome's `esp32_camera` has **no recognition features**. It handles capture and image adjustments only. It needs PSRAM. It appears in HA as a camera entity through the native API. `idle_framerate` defaults to 0.1 fps, and HA picture cards refresh snapshots about every 10 s ([esp32_camera docs](https://esphome.io/components/esp32_camera/)). ESP32-S3 boards (XIAO ESP32S3 Sense, Freenove S3, AtomS3R-CAM) are supported.
- **Role:** This is the camera half of any HA-side option (3–6). IR keeps working on the same device, as today.

### 2b. ESPHome plus `nliaudat/esphome_ai_component`: on-device recognition

This is an external component that is being upstreamed into ESPHome ([repo](https://github.com/nliaudat/esphome_ai_component), MIT, pushed 2026-12-13).

- **Readers:**
  - `ssocr_reader_runner`: on-device seven-segment OCR with no AI. It is **alpha**. It takes a `crop_x/y/w/h` crop and a `digit_count` of 7 or fewer, and publishes only when every digit is recognised and the validator accepts the value ([README](https://github.com/nliaudat/esphome_ai_component/blob/main/components/ssocr_reader_runner/README.md)).
  - `meter_reader_tflite`: TFLite digit models with crop zones and `update_interval` (the example uses 60s).
  - `value_validator`: outlier rejection, with an `allow_negative_rates` option.
  - `tflite_image`: generic image classification. It could in principle classify icons with a custom-trained model. **Unverified.**
- **Boards:** It ships board files for ESP32-CAM AI-Thinker, XIAO ESP32-S3 Sense, Freenove ESP32-S3, generic S3 N16R8, and others.
- **Requirements:** **ESPHome 2026.12.0 or newer.** It overrides the built-in `camera` and `camera_encoder` components with vendored copies.
- **Upstream status:** The relevant upstream PRs are all **open, not merged** as of 2026-12-13: `seven_segment_ocr` esphome#22999, `ssocr_reader` #23000, `camera_decoder` #22767, `tflite_micro_runtime` #21288, `tflite_image` #23109 and `tflite_camera` #23211.
- **Icons:** There is no built-in icon or on/off-region reader. Options are a custom `lambda` over the decoded grayscale frame (a brightness check on fixed ROIs) or a trained `tflite_image` model. **Unverified.**
- **IR on the same device: Yes.** It is ordinary ESPHome, so `remote_transmitter` on GPIO14 stays as it is. **Unverified:** whether RAM and PSRAM headroom on the AI-Thinker is enough for camera, decoder, OCR, API and IR together. An ESP32-S3 with 8 MB PSRAM gives more margin.
- **Latency:** Set by `update_interval`. Seconds should be possible, but there is no published benchmark. **Unverified.**
- **Maintenance:** Medium to high. It is alpha, depends on a recent ESPHome, and overrides built-in components, so ESPHome upgrades may break it until the PRs land.

## 3. ssocr (the command-line tool)

- **What it is:** A C program that reads "one row of digits" from a seven-segment display in an image ([README](https://github.com/auerswal/ssocr)). It is actively maintained: v2.26.0 came out 2026-11-01 ([NEWS](https://github.com/auerswal/ssocr/blob/master/NEWS)). It has tuning commands for crop, threshold, rotate, shear, dilation, erosion and similar. It also has decimal-point recognition and a few letters ("h", "r" in the full charset).
- **Accuracy:** Good on a clean, well-cropped, high-contrast row once the threshold and dilation are tuned. It is sensitive to glare and to changes in exposure. One row per invocation, so each digit row needs its own crop. No icons.
- **HA path:** Through the HA integration (option 4), or a `command_line` or `shell_command` script that pulls the camera snapshot. The script route is **unverified**: it would need ssocr in the HA environment, which the container image provides (see option 4).
- **IR:** Not relevant here. The ESP32-CAM stays snapshot plus IR (option 2a).

## 4. HA "Seven Segments OCR" integration (`seven_segments`)

- **Still supported?** **Yes, as a legacy integration.** It is still in HA core, with manifest `"quality_scale": "legacy"` and codeowner @fabaff ([manifest](https://github.com/home-assistant/core/blob/dev/homeassistant/components/seven_segments/manifest.json)). The docs page shows it as a "Legacy integration" with YAML-only configuration and about 75 active installs ([docs](https://www.home-assistant.io/integrations/seven_segments/)). No deprecation notice was found.
- **ssocr is bundled:** The official HA container image builds ssocr (`SSOCR_VERSION=2.25.1`) into `/usr/local` ([home-assistant/docker Dockerfile](https://github.com/home-assistant/docker/blob/main/Dockerfile)). So it works on HA OS and Container installs without extra installs.
- **How it works:** It is an `image_processing` entity. It saves the camera image as PNG and runs `ssocr crop x y w h -d <digits> -t <threshold> rotate <r> <extra_arguments>`. The output string becomes the state ([source](https://github.com/home-assistant/core/blob/dev/homeassistant/components/seven_segments/image_processing.py)). There is **one crop per entity**, so you need separate entities for Room Temperature, Set Temperature and Heater Timer.
- **Latency:** The `image_processing` default `SCAN_INTERVAL` is **10 s** ([source](https://github.com/home-assistant/core/blob/dev/homeassistant/components/image_processing/__init__.py)). It can be changed with `scan_interval` or triggered with `image_processing.scan`. Each scan pulls a snapshot from the ESPHome camera.
- **Icons:** Not supported. On/off has to be inferred from "no digits detected" (the state becomes `None` and a warning is logged), or from a separate check.
- **Maintenance:** Low code burden, but tuning is fragile: thresholds drift with ambient light and glare. As a legacy integration it gets no new features.
- **IR:** The ESP32-CAM stays one device (snapshot plus IR).

## 5. Small ML / TFLite digit models

- **On-device:** See options 1 and 2b. Both run TFLite Micro on the ESP32. AI-on-the-edge's `dig-class11` is the most proven model for LCD digits. You can train models on your own images ([Learn models with your own images](https://github.com/jomjol/AI-on-the-edge-device-docs/blob/main/docs/Learn-models-with-your-own-images.md)).
- **HA-side:** No maintained, off-the-shelf HA integration runs a generic TFLite digit classifier on camera crops. The core `tensorflow` image_processing integration is object detection, not digit classification. Not re-verified this session. Doing it HA-side means custom Python (AppDaemon or pyscript) running a classifier on fixed crops. **Unverified** as a turnkey path.
- **Icons:** Only possible with a model trained on icon crops. The Heater's icons are fixed, so a tiny classifier or a brightness threshold would work. Either way it is custom work.

## 6. Local vision LLMs (Ollama + LLM Vision, or HA AI Task)

- **Two HA paths:**
  - **LLM Vision** custom integration (HACS): v1.7.2 released 2026-09-03 ([repo](https://github.com/valentinfrlch/ha-llmvision), [site](https://llmvision.org/)). It supports Ollama and Open WebUI locally. Its **Data** action "analyzes and updates a Home Assistant entity with data extracted from an image", and writes to `input_number`, `input_text`, `input_select` and `input_boolean` (not `sensor`).
  - **HA AI Task (core):** `ai_task.generate_data` with `attachments: media-source://camera/<camera>` and a `structure` of number and text fields. The result comes back as typed fields ([AI Task docs](https://www.home-assistant.io/integrations/ai_task/)). The core **Ollama** integration implements AI Task with `GENERATE_DATA` and `SUPPORT_ATTACHMENTS`, plus structured output ([source](https://github.com/home-assistant/core/blob/dev/homeassistant/components/ollama/ai_task.py)). Ollama accepts a JSON schema in `format` for vision models ([docs](https://docs.ollama.com/capabilities/structured-outputs)). **No custom integration is needed.**
- **Accuracy:** **Unverified.** No primary benchmark exists for small local vision models reading seven-segment LCDs. Expect good reading of on/off and icons in plain words ("which heat icons are lit"), but some risk of misread or invented digits, especially on the small Set Temperature and Heater Timer row. It needs validation in HA templates (range checks, agreement across consecutive reads).
- **Latency and hardware:** **Unverified, estimate only.** A small (roughly 2–9B) vision model takes about a second or a few seconds per image on a GPU, and tens of seconds on CPU only. It needs an always-on machine running Ollama with enough RAM or VRAM. A Raspberry Pi-class HA host is not enough. Polling every few seconds keeps that machine busy constantly. Every 30–60 s, or triggered on change, is more realistic.
- **Maintenance:** Prompt and model upgrades can change behaviour. On the other hand, it needs no geometry tuning and copes with small camera shifts.
- **IR:** The ESP32-CAM stays one device (snapshot plus IR).

## 7. Other credible options found

- **DocBig ESP32-Display-Reader** ([repo](https://github.com/DocBig/ESP32-Display-Reader), MIT, [HA forum thread](https://community.home-assistant.io/t/esp32-display-reader-optical-reader-for-7-segment-displays-and-symbols-using-a-camera-with-mqtt-and-home-assistant-integration/1001297), announced 2026-04-03, pushed 2026-11-04, 14 stars)
  - Arduino firmware for ESP32-CAM (AI-Thinker) or WROVER. It reads **7-segment digits and on/off status symbols** with ROIs and editable segment profiles. MQTT with HA Discovery, a configurable publish interval, and a web UI. The board must have PSRAM.
  - **Closest feature match** to this Display, since it handles digits and icons. But LCDs are only "conditionally suitable" and need external lighting. The Heater's Display is backlit, which may help. **Unverified.**
  - No IR transmit is listed, so IR would need a second device or a fork.
  - Young, single-author project, and the docs are in German.
- **Fixed-ROI segment sampling (custom).** Because the geometry is fixed, you can sample the brightness of each known segment and icon region, then decode digits from a lookup table of 7 segment bits. This handles blank, digits and icons the same way. It can run:
  - **on-device** as an ESPHome `lambda` on a decoded grayscale frame (`camera_decoder` from option 2b), keeping IR on the same device, or
  - **HA-side** in AppDaemon or pyscript with Pillow or OpenCV on the camera snapshot.

  No turnkey implementation was verified. It is custom code, but small and easy to reason about. This is the same principle DocBig's "segment profiles" appear to use.

---

## Comparison

| Option | Where it runs | Segment digits | Icons / on-off | Refresh | Extra hardware | Maintenance | HA path | IR on same device |
|---|---|---|---|---|---|---|---|---|
| 1. AI-on-the-edge-device | ESP32-CAM (own firmware) | Good (`dig-class11` for LCD) | No icons; blank likely "N" or error | Minutes (interval in min; ~3 min "lowest" per FAQ); on-demand via MQTT/REST | SD card; **second ESP for IR** | Low once tuned; separate firmware; meter-oriented checks to relax | MQTT Discovery / REST | **No** (no IR TX; GPIO14 is SD CLK) |
| 2a. ESPHome snapshot only | ESP32 / S3 | n/a (feeds 3–6) | n/a | Snapshot on demand | None | Low | Native API camera | **Yes** (today) |
| 2b. ESPHome + esphome_ai_component | ESP32 / S3 | ssocr-style or TFLite on-device; alpha | Not built in; custom lambda or trained model | `update_interval`, likely seconds (unverified) | None (S3 with 8 MB PSRAM gives margin) | **High**: alpha, ESPHome ≥2026.12, upstream PRs unmerged | Native API sensors | **Yes** (RAM headroom unverified) |
| 3/4. HA `seven_segments` (ssocr) | HA host | Good if tuned; glare- and threshold-sensitive; one row per entity | No | 10 s default, adjustable | None (ssocr ships in the HA image) | Low code, fiddly tuning; legacy integration | Core `image_processing` entities | **Yes** (camera stays snapshot + IR) |
| 5. TFLite models, HA-side | HA host | Good with a trained model | Only with a trained model | Seconds | None | High (custom code, no turnkey integration) | AppDaemon / pyscript | **Yes** |
| 6. Local vision LLM (Ollama via AI Task or LLM Vision) | Ollama box | Unverified; risk of misreads on the small row | **Good** (natural language) | ~seconds on GPU, tens of seconds on CPU (estimate) | Always-on GPU or strong CPU host | Medium (prompt and model drift); no geometry tuning | Core AI Task → template sensors; or LLM Vision → input_* | **Yes** |
| 7a. DocBig ESP32-Display-Reader | ESP32-CAM (Arduino) | Designed for 7-seg; LCD "conditional" | **Yes** (on/off symbol ROIs) | Configurable interval | **Second ESP for IR** (or fork) | Medium-high (young single-author project) | MQTT Discovery | **No** (not documented) |
| 7b. Fixed-ROI segment sampling | On-device (ESPHome lambda) or HA | High if the mount is rigid (inference) | **Yes** (same mechanism) | Seconds | None | Medium (small custom code; recalibrate if the mount moves) | Native API sensors, or HA script | **Yes** if on-device |

## Key trade-offs for #10

- **One all-in-one device with IR:** Only ESPHome-based paths qualify: 2b, or 7b on-device. Both need custom or alpha code. Options 1 and 7a are standalone firmwares with no IR TX, so they force a second device.
- **Least custom code:** The HA `seven_segments` integration is core, ssocr is bundled, and it refreshes every 10 s. But it does not read icons and needs careful threshold tuning per row. It pairs naturally with the existing ESPHome snapshot-plus-IR device.
- **Icons:** Only vision LLMs, DocBig's symbol ROIs and fixed-ROI sampling handle icons. Classic ssocr and AI-on-the-edge do not.
- **Hybrids:** Many combinations are possible. One example: on-device or HA-side brightness check for on/off and icons, plus `seven_segments` for digits. Another is an LLM only as a slow cross-check.

## Unverified items (validate on real images before committing)

- Actual read accuracy of every option on *this* Display, especially the small Set Temperature and Heater Timer row, and glare from the backlight through the camera.
- AI-on-the-edge round duration on ESP32-CAM, and the shortest workable interval.
- RAM and PSRAM headroom for esphome_ai_component plus API plus `remote_transmitter` on the AI-Thinker.
- DocBig Display-Reader performance on backlit LCDs.
- Local vision LLM latency and digit accuracy on the target host hardware.
- Whether HA-side TFLite has any maintained turnkey integration (none found).
