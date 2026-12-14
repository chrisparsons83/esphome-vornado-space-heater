# Read the Display on-device by fixed-region segment sampling

The device itself reads the Heater's Display. It checks the brightness of fixed pixel regions: each 7-segment digit's segments, the three Mode labels, and the Heater Timer digits. It does not use OCR, a model, or processing in Home Assistant. Every value sits in a fixed place on the Display, and a 3D-printed mount holds the camera rigid. That makes simple region checks the cheapest reliable reader. They read the Mode labels, which ssocr can't. They need no GPU, unlike a vision LLM. They keep IR control on the same device, unlike AI-on-the-edge. And they avoid depending on the alpha `esphome_ai_component`.

## Considered Options

- **HA `seven_segments` (ssocr)**: reads digits only, not the Mode labels, and is sensitive to glare.
- **Local vision LLM (Ollama / AI Task)**: best at the labels, but needs an always-on GPU or a strong host.
- **`esphome_ai_component` OCR / TFLite**: alpha, with upstream PRs not yet merged. Only its JPEG decoder approach is borrowed.
- **AI-on-the-edge-device**: refreshes in minutes and can't send IR, so it would need a second device.
- **Region sampling in HA**: kept only as a fallback. If the AI-Thinker can't cope, change boards rather than move the reading off the device.

## Consequences

- Frames are captured as JPEG, cropped to the LCD with `window:`, and decoded to grayscale on the device, so the HA camera stream still works.
- Region coordinates are fixed values in the YAML. If the mount moves, they must be re-tuned from a snapshot and pushed with an OTA update.
- The device publishes interpreted values: Display lit, Room Temperature, Set Temperature, Mode, Heater Timer, and a Display-readable diagnostic. It samples about once a second and publishes a value only when it changes and the same value was read on 2 frames in a row.
- For about 8 s after Off, the Heater reads as on, because the Display stays lit during the countdown.
