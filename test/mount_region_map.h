#pragma once

// The region map tuned on the mount snapshots in fixtures/. Written by
// tools/tuning/render.py from the same JSON as heater-cam.yaml: don't edit it by
// hand. Backlight thresholds are brightnesses; every other threshold is a
// percentage of the backlight level.

#include "display_decoder.h"

inline const esphome::vornado_heater::RegionMap MOUNT_REGION_MAP = {
    /* backlight */ {{{85, 116, 5, 6, 60}, {85, 42, 12, 8, 60}, {248, 110, 12, 10, 60}}},
    /* blank_ceiling */ 30,
    /* alignment: the bezel left of, above and below the LCD */
    {{{58, 117, 1, 4, 73}, {70, 32, 4, 1, 82}, {240, 195, 4, 1, 64}}},
    /* left_edge */ {63, 117, 1, 4, 73},
    /* glare */ 235,
    /* display_temperature */
    {{
        // tens: a b c d e f g
        {{{146, 52, 8, 2, 89},
          {162, 57, 1, 8, 79},
          {161, 88, 2, 8, 79},
          {148, 106, 6, 1, 85},
          {133, 87, 2, 8, 81},
          {133, 64, 2, 8, 79},
          {138, 79, 6, 1, 87}}},
        // ones
        {{{184, 51, 6, 2, 84},
          {203, 60, 1, 8, 76},
          {204, 87, 1, 6, 77},
          {184, 105, 8, 1, 81},
          {175, 86, 1, 6, 78},
          {174, 61, 2, 8, 78},
          {182, 78, 8, 1, 81}}},
    }},
    /* set_temperature */
    {{
        // tens: a b c d e f g
        {{{167, 136, 6, 3, 91},
          {180, 144, 3, 6, 86},
          {181, 165, 2, 6, 86},
          {169, 173, 6, 3, 82},
          {162, 160, 2, 8, 85},
          {163, 153, 2, 6, 85},
          {162, 155, 6, 2, 85}}},
        // ones
        {{{193, 136, 6, 2, 89},
          {208, 144, 2, 6, 86},
          {208, 161, 3, 6, 87},
          {196, 173, 6, 2, 86},
          {190, 165, 2, 6, 85},
          {189, 145, 3, 6, 87},
          {198, 154, 8, 2, 88}}},
    }},
    /* heater_timer_tens: b c */
    {{{111, 144, 2, 6, 89}, {110, 162, 3, 6, 85}}},
    /* heater_timer_ones */
    {{{130, 137, 6, 2, 93},
      {138, 142, 3, 8, 90},
      {138, 162, 3, 6, 84},
      {128, 174, 6, 2, 86},
      {120, 162, 2, 6, 85},
      {120, 145, 2, 6, 87},
      {125, 155, 8, 3, 87}}},
    /* high_heat */ {78, 61, 30, 5, 99},
    /* low_heat */ {85, 79, 30, 2, 99},
    /* fan_only */ {80, 96, 34, 2, 98},
};
