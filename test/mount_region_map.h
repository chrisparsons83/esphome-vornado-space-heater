#pragma once

// The region map tuned on the mount snapshots in fixtures/. Written by
// tools/tuning/render.py from the same JSON as heater-cam.yaml: don't edit it by
// hand. Backlight thresholds are brightnesses; every other threshold is a
// percentage of the backlight level.

#include "display_decoder.h"

inline const esphome::vornado_heater::RegionMap MOUNT_REGION_MAP = {
    /* backlight */ {{{123, 119, 5, 6, 60}, {149, 49, 12, 8, 60}, {281, 126, 12, 10, 60}}},
    /* blank_ceiling */ 30,
    /* alignment: the bezel left of, above and below the LCD */
    {{{117, 124, 1, 4, 75}, {195, 40, 4, 1, 65}, {192, 209, 4, 1, 64}}},
    /* left_edge */ {122, 124, 1, 4, 75},
    /* glare */ 235,
    /* display_temperature */
    {{
        // tens: a b c d e f g
        {{{211, 65, 8, 1, 86},
          {223, 71, 1, 8, 79},
          {221, 100, 1, 8, 78},
          {208, 120, 6, 1, 81},
          {192, 100, 1, 8, 81},
          {194, 78, 1, 8, 79},
          {200, 91, 6, 2, 84}}},
        // ones
        {{{248, 67, 6, 1, 85},
          {265, 76, 1, 8, 77},
          {263, 109, 1, 6, 77},
          {239, 122, 8, 2, 80},
          {234, 100, 1, 6, 78},
          {236, 78, 1, 8, 75},
          {245, 94, 8, 2, 81}}},
    }},
    /* set_temperature */
    {{
        // tens: a b c d e f g
        {{{222, 152, 6, 3, 89},
          {233, 160, 3, 8, 84},
          {232, 180, 2, 6, 85},
          {222, 189, 6, 3, 83},
          {213, 176, 3, 8, 84},
          {215, 166, 2, 8, 83},
          {214, 170, 6, 3, 83}}},
        // ones
        {{{250, 155, 8, 2, 89},
          {261, 163, 2, 8, 84},
          {260, 182, 2, 6, 87},
          {249, 192, 6, 3, 89},
          {241, 180, 2, 6, 85},
          {242, 160, 3, 8, 87},
          {251, 173, 8, 3, 88}}},
    }},
    /* heater_timer_tens: b c */
    {{{165, 152, 3, 6, 89}, {163, 172, 3, 6, 84}}},
    /* heater_timer_ones */
    {{{183, 149, 8, 2, 90},
      {192, 155, 2, 8, 88},
      {190, 177, 2, 6, 85},
      {179, 185, 6, 2, 86},
      {172, 174, 2, 8, 84},
      {174, 153, 2, 8, 88},
      {178, 166, 8, 3, 86}}},
    /* high_heat */ {137, 69, 30, 4, 99},
    /* low_heat */ {145, 88, 30, 2, 100},
    /* fan_only */ {139, 105, 30, 2, 99},
};
