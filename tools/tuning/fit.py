"""Fits the region map to fixtures whose readings are known.

  python3 tools/tuning/fit.py MAP TRUTH FIXTURES_DIR            report only
  python3 tools/tuning/fit.py MAP TRUTH FIXTURES_DIR --fit OUT  re-fit, write OUT

MAP is the region map as JSON (see region_map.json). TRUTH gives, for each
fixture name, what its Display shows:
  {"low_heat_68_dim": {"display": "70", "set": "68", "mode": "low_heat", "timer": " 3"},
   "fan_only_dim": {"display": "70", "set": "FA", "mode": "fan_only"},
   "countdown_8": {"countdown": "8"}, "off": {"off": true}}

The report gives every segment and label's brightness as a percentage of the
frame's backlight level, on the fixtures where it should be dark and where it
should not, and the margin between them, with the camera at rest and moved by
up to SLIDE px. --fit moves each segment and label (by up to 3 px) and resizes
it for the biggest margin over those slides, then puts its threshold midway. A region the fixtures never show both lit and unlit keeps its
threshold, and is listed. A Mode label's margin is smaller than a segment's
(around 5-10): one that fails makes the Display unreadable, never a wrong Mode.
"""
import itertools
import json
import sys

SLIDE = 2
DIGITS = {"0": "abcdef", "1": "bc", "2": "abdeg", "3": "abcdg", "4": "bcfg", "5": "acdfg", "6": "acdefg",
          "7": "abc", "8": "abcdefg", "9": "abcdfg", "F": "aefg", "A": "abcefg", " ": ""}
SEGMENTS = "abcdefg"
LABELS = ("high_heat", "low_heat", "fan_only")


def load_pgm(path):
    data = open(path, "rb").read()
    magic, size, _, pixels = data.split(b"\n", 3)
    width, height = map(int, size.split())
    return width, height, pixels


def mean(image, region):
    width, height, pixels = image
    x, y, w, h = region[:4]
    if x < 0 or y < 0 or x + w > width or y + h > height:
        return None
    return sum(pixels[(y + j) * width + x + i] for j in range(h) for i in range(w)) // (w * h)


def regions(region_map):
    """Every segment and label, by name."""
    named = {}
    for field in ("display_temperature", "set_temperature", "heater_timer"):
        for place in ("tens", "ones"):
            for segment, region in region_map[field][place].items():
                named[f"{field}.{place}.{segment}"] = region
    for label in LABELS:
        named[label] = region_map[label]
    return named


def expected_dark(truth):
    """Region name -> whether it should be dark, or None for a blank Display."""
    if truth.get("off"):
        return None
    display, set_, timer = truth.get("display", "  "), truth.get("set", "  "), truth.get("timer", "  ")
    if "countdown" in truth:
        display, set_, timer = " " + truth["countdown"], "  ", "  "
    dark = {}
    for field, text in (("display_temperature", display), ("set_temperature", set_), ("heater_timer", timer)):
        for place, char in zip(("tens", "ones"), text):
            segments = "bc" if field == "heater_timer" and place == "tens" else SEGMENTS
            for segment in segments:
                dark[f"{field}.{place}.{segment}"] = segment in DIGITS[char]
    for label in LABELS:
        dark[label] = truth.get("mode") == label
    return dark


def main():
    region_map = json.load(open(sys.argv[1]))
    truth = json.load(open(sys.argv[2]))
    images = {name: load_pgm(f"{sys.argv[3]}/{name}.pgm") for name in truth}
    fit_path = sys.argv[sys.argv.index("--fit") + 1] if "--fit" in sys.argv else None
    lit = {name: image for name, image in images.items() if not truth[name].get("off")}
    level = {name: sum(mean(image, r) for r in region_map["backlight"]) / len(region_map["backlight"])
             for name, image in images.items()}
    dark = {name: expected_dark(truth[name]) for name in lit}
    slides = list(itertools.product(range(-SLIDE, SLIDE + 1), repeat=2))

    print("Backlight patches and alignment strips (% of backlight level), left edge:")
    for name, image in images.items():
        patches = [mean(image, r) for r in region_map["backlight"]]
        strips = [round(mean(image, r) * 100 / max(level[name], 1)) for r in region_map["alignment"]]
        edge = round(mean(image, region_map["left_edge"]) * 100 / max(level[name], 1))
        print(f"  {name:30s} backlight {patches} alignment {strips} left_edge {edge}")

    def score(name, region, moves):
        darks, unlit = [], []
        for fixture, image in lit.items():
            for dx, dy in moves:
                value = mean(image, [region[0] - dx, region[1] - dy, region[2], region[3]])
                (darks if dark[fixture][name] else unlit).append(value * 100 / level[fixture])
        if not darks or not unlit:
            return None
        return min(unlit) - max(darks), (max(darks) + min(unlit)) / 2, max(darks), min(unlit)

    print(f"\nSegments and labels, % of backlight level, at rest and moved by up to {SLIDE} px:")
    no_data, margins = [], []
    for name, region in regions(region_map).items():
        best = region[:4]
        if fit_path:
            upright = region[3] > region[2]
            if name in LABELS:
                # Kept centred on the label's printing as it narrows
                sizes = [(w, h) for w in (30, 34, 38, 42) for h in (2, 3, 4, 5)]
            elif upright:
                sizes = [(w, region[3]) for w in (1, 2, 3)] + [(region[2], h) for h in (6, 8)]
            else:
                sizes = [(region[2], h) for h in (1, 2, 3)] + [(w, region[3]) for w in (6, 8)]
            def placed(w, h, dx, dy):
                centre = (region[2] - w) // 2 if name in LABELS else 0
                return [region[0] + dx + centre, region[1] + dy, w, h]
            scored = [(score(name, placed(w, h, dx, dy), slides), placed(w, h, dx, dy))
                      for (w, h), dx, dy in itertools.product(sizes, range(-3, 4), range(-3, 4))]
            scored = [s for s in scored if s[0]]
            if scored:
                best = max(scored, key=lambda s: s[0][0])[1]
        at_rest = score(name, best, [(0, 0)])
        moved = score(name, best, slides)
        if at_rest is None:
            no_data.append(name)
            print(f"  {name:32s} {best} not seen both lit and unlit: threshold kept at {region[4]}")
            continue
        if fit_path:
            region[:] = best + [round(moved[1])]
        margins.append((moved[0], name))
        print(f"  {name:32s} {region[:4]} dark up to {moved[2]:5.1f}, unlit from {moved[3]:5.1f}: "
              f"threshold {region[4]}, margin {moved[0]:.1f}")
    margins.sort()
    print("\nSmallest margins:", ", ".join(f"{name} {margin:.1f}" for margin, name in margins[:5]))
    if no_data:
        print("No data for:", ", ".join(no_data))
    if fit_path:
        json.dump(region_map, open(fit_path, "w"), indent=1)


if __name__ == "__main__":
    main()
