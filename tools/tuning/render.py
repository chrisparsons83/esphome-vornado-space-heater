"""Writes the region map from JSON into heater-cam.yaml and test/mount_region_map.h,
so the firmware and the host tests always carry the same numbers.

  python3 tools/tuning/render.py tools/tuning/region_map.json
"""
import json
import re
import sys

from fit import LABELS, SEGMENTS

region_map = json.load(open(sys.argv[1]))


def yaml_region(r):
    return "[" + ", ".join(str(v) for v in r) + "]"


def c_region(r):
    return "{" + ", ".join(str(v) for v in r) + "}"


lines = [
    "  region_map:",
    "    # Patches of blank background, spread out: lit if any is at or above its",
    "    # threshold, a brightness",
    "    backlight:",
    *[f"      - {yaml_region(r)}" for r in region_map["backlight"]],
    "    # Every backlight patch of a blank Display is below this",
    f"    blank_ceiling: {region_map['blank_ceiling']}",
    "    # A region this bright is washed out by glare",
    f"    glare: {region_map['glare']}",
    "    # From here on, a threshold is a percentage of the backlight level (the mean",
    "    # of the backlight patches)",
    "    # Strips of the dark bezel just outside the LCD's edges: dark below the",
    "    # threshold. One that is not means the camera has moved 3 px or more",
    "    # towards it.",
    "    alignment:",
    *[f"      - {yaml_region(r)}  # {why}" for r, why in
      zip(region_map["alignment"], ("left of the left edge", "above the top edge", "below the bottom edge"))],
    "    # Backlight just inside the left edge: lit at or above the threshold, for a",
    "    # camera moved the other way (the right edge has no region of its own)",
    f"    left_edge: {yaml_region(region_map['left_edge'])}",
    "    # Digit segments and Mode labels: dark below the threshold",
]
for field in ("display_temperature", "set_temperature", "heater_timer"):
    lines.append(f"    {field}:")
    for place in ("tens", "ones"):
        note = "  # only ever a 1 or blank" if field == "heater_timer" and place == "tens" else ""
        lines.append(f"      {place}:{note}")
        lines += [f"        {s}: {yaml_region(r)}" for s, r in sorted(region_map[field][place].items())]
lines.append("    # Mode labels")
lines += [f"    {k}: {yaml_region(region_map[k])}" for k in LABELS]

yaml_path = "heater-cam.yaml"
text = open(yaml_path).read()
block = re.compile(r"  region_map:\n(?:    .*\n|\s*\n)*?(?=\n# )")
if len(block.findall(text)) != 1:
    sys.exit("can't find the one region_map block in heater-cam.yaml")
open(yaml_path, "w").write(block.sub(lambda _: "\n".join(lines) + "\n", text))


def digit(segments, indent):
    return "{{" + (",\n" + " " * indent).join(c_region(segments[s]) for s in SEGMENTS) + "}}"


def pair(field):
    return (f"{{{{\n        // tens: a b c d e f g\n        {digit(region_map[field]['tens'], 10)},\n"
            f"        // ones\n        {digit(region_map[field]['ones'], 10)},\n    }}}}")


timer = region_map["heater_timer"]
header = f"""#pragma once

// The region map tuned on the mount snapshots in fixtures/. Written by
// tools/tuning/render.py from the same JSON as heater-cam.yaml: don't edit it by
// hand. Backlight thresholds are brightnesses; every other threshold is a
// percentage of the backlight level.

#include "display_decoder.h"

inline const esphome::vornado_heater::RegionMap MOUNT_REGION_MAP = {{
    /* backlight */ {{{{{', '.join(c_region(r) for r in region_map['backlight'])}}}}},
    /* blank_ceiling */ {region_map['blank_ceiling']},
    /* alignment: the bezel left of, above and below the LCD */
    {{{{{', '.join(c_region(r) for r in region_map['alignment'])}}}}},
    /* left_edge */ {c_region(region_map['left_edge'])},
    /* glare */ {region_map['glare']},
    /* display_temperature */
    {pair('display_temperature')},
    /* set_temperature */
    {pair('set_temperature')},
    /* heater_timer_tens: b c */
    {{{{{c_region(timer['tens']['b'])}, {c_region(timer['tens']['c'])}}}}},
    /* heater_timer_ones */
    {digit(timer['ones'], 6)},
    /* high_heat */ {c_region(region_map['high_heat'])},
    /* low_heat */ {c_region(region_map['low_heat'])},
    /* fan_only */ {c_region(region_map['fan_only'])},
}};
"""
open("test/mount_region_map.h", "w").write(header)
print("wrote heater-cam.yaml and test/mount_region_map.h")
