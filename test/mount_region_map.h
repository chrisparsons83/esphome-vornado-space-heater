#pragma once

// The region map tuned on the mount snapshots in fixtures/. Written by
// tools/tuning/render.py from the same JSON as heater-cam.yaml: don't edit it by
// hand. Backlight thresholds are brightnesses; every other threshold is a
// percentage of the backlight level.

#include "display_decoder.h"

inline const esphome::vornado_heater::RegionMap MOUNT_REGION_MAP = {
    /* backlight */ {{{121, 120, 5, 6, 60}, {148, 50, 12, 8, 60}, {280, 127, 12, 10, 60}}},
    /* blank_ceiling */ 30,
    /* alignment: the bezel left of, above and below the LCD */
    {{{112, 118, 1, 4, 25}, {195, 39, 4, 1, 28}, {195, 212, 4, 1, 75}}},
    /* left_edge */ {119, 118, 1, 4, 65},
    /* glare */ 235,
    /* display_temperature */
    {{
        // tens: a b c d e f g
        {{{207, 65, 8, 1, 87},
          {223, 72, 1, 8, 80},
          {221, 100, 1, 6, 78},
          {204, 122, 8, 1, 77},
          {191, 98, 2, 8, 80},
          {193, 76, 2, 8, 79},
          {198, 93, 6, 1, 80}}},
        // ones
        {{{248, 67, 6, 2, 82},
          {266, 77, 1, 8, 76},
          {264, 107, 1, 6, 75},
          {240, 125, 8, 1, 75},
          {234, 102, 2, 6, 76},
          {236, 77, 1, 8, 77},
          {245, 96, 8, 1, 78}}},
    }},
    /* set_temperature */
    {{
        // tens: a b c d e f g
        {{{223, 155, 6, 3, 88},
          {233, 164, 3, 8, 82},
          {232, 182, 2, 6, 85},
          {218, 192, 8, 3, 84},
          {213, 179, 3, 6, 84},
          {215, 167, 1, 8, 84},
          {214, 173, 6, 3, 83}}},
        // ones
        {{{251, 158, 8, 2, 88},
          {261, 166, 3, 8, 86},
          {260, 186, 2, 8, 84},
          {247, 195, 8, 3, 86},
          {241, 184, 2, 6, 83},
          {242, 163, 3, 8, 85},
          {253, 177, 8, 2, 87}}},
    }},
    /* heater_timer_tens: b c */
    {{{164, 155, 3, 8, 86}, {162, 176, 3, 8, 82}}},
    /* heater_timer_ones */
    {{{179, 151, 8, 3, 87},
      {191, 158, 3, 8, 85},
      {189, 181, 3, 6, 83},
      {179, 188, 6, 3, 85},
      {171, 176, 3, 8, 82},
      {173, 156, 3, 8, 85},
      {179, 170, 8, 2, 84}}},
    /* high_heat */ {137, 71, 34, 3, 100},
    /* low_heat */ {141, 88, 30, 4, 100},
    /* fan_only */ {137, 106, 30, 2, 98},
};
