# Read the Display on-device by fixed-region segment sampling

The device itself reads the Heater's Display. It checks the brightness of fixed pixel regions: each 7-segment digit's segments, the three Mode labels, and the Heater Timer digits. It does not use OCR, a model, or processing in Home Assistant. Every value sits in a fixed place on the Display, and a 3D-printed mount holds the camera rigid. That makes simple region checks the cheapest reliable reader. They read the Mode labels, which ssocr can't. They need no GPU, unlike a vision LLM. They keep IR control on the same device, unlike AI-on-the-edge. And they avoid depending on the alpha `esphome_ai_component`.

## Considered Options

- **HA `seven_segments` (ssocr)**: reads digits only, not the Mode labels, and is sensitive to glare.
- **Local vision LLM (Ollama / AI Task)**: best at the labels, but needs an always-on GPU or a strong host.
- **`esphome_ai_component` OCR / TFLite**: alpha, with upstream PRs not yet merged. Only its JPEG decoder approach is borrowed.
- **AI-on-the-edge-device**: refreshes in minutes and can't send IR, so it would need a second device.
- **Region sampling in HA**: kept only as a fallback. If the AI-Thinker can't cope, change boards rather than move the reading off the device.

## Consequences

- Frames are captured as JPEG and decoded to grayscale on the device, so the HA camera stream still works. The camera keeps its full frame rather than cropping to the LCD, so there is room around the LCD when the mount moves, and runs at fixed exposure and gain, so a region's brightness depends on the Display and not on the rest of the frame.
- Thresholds are percentages of the frame's backlight level, not brightnesses. The Display dims to about half 20 s after a press, which makes a lit segment on the bright Display as bright as the background of the dimmed one: no fixed threshold reads both.
- Region coordinates are fixed values in the YAML. Strips just outside and inside the LCD's edges catch a camera moved 3 px or more, and the regions are sized to read right at anything less, so a moved camera makes the Display unreadable rather than wrong. A slide of the camera is handled by the amendment below. Tilt, rotation or a change of distance still needs the regions re-tuned from snapshots and pushed with an OTA update.
- The device publishes interpreted values: Display lit, Room Temperature, Set Temperature, Mode, Heater Timer, and a Display-readable diagnostic. It samples about once a second and publishes a value only when it changes and the same value was read on 2 frames in a row. Display lit needs only the backlight to agree on those 2 frames, so it keeps updating while the rest of the Display can't be read, and a Blind Off can follow it.
- The Countdown after an Off is recognised (one digit and nothing else lit) and read as off, though the Display is still lit.

## Amendment: a slide is realigned on the device

The region map stays fixed relative to the Display. A slide of the whole camera frame is handled as a move of the whole map: two Region offset entities, X and Y, in whole pixels within 20 of zero, kept across reboots, are added to every region (backlight patches, alignment marks, digit segments and Mode labels).

When the Display is lit and the edge checks fail (the alignment marks, or the lit strip inside the left edge), the device searches the Region offsets within 20 px of the current one, and within 20 px of zero. It keeps the block of Region offsets where the edge checks pass, the Display decodes validly and the readings agree, takes the Region offset nearest the middle of that block and, once two frames in a row agree on it to within 1 px, publishes it to the Region offset entities and records it in Last Problem. The middle can be a pixel off the true slide, which the decoder's 2 px tolerance absorbs. The block must include a solid square of 3×3 Region offsets: a slide fits over such a square, while a camera that has also tilted or moved closer can fit at a stray one and read wrong. A slide at the very limit of the range can have its square cut off, and then isn't found. Two frames are needed so that one bad frame, such as a reflection over an edge strip, doesn't move the stored Region offset. More than one separate block of Region offsets, or Region offsets that read differently, leave the Display unreadable and the Region offset unchanged, as does no Region offset fitting at all. A blank Display is never searched.
