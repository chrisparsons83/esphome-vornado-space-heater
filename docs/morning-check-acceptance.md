# Morning Check: manual acceptance checklist

Run in Home Assistant, against the real Heater or a stand-in climate entity. There is no automated HA harness.
The blueprint is `blueprints/automation/morning_check.yaml`.

## Setup

- [ ] Import the blueprint (Settings > Automations & scenes > Blueprints > Import blueprint, with the file's URL).
- [ ] Create the **Heater on today** helper: Settings > Devices & services > Helpers > Create helper > History stats.
      Entity = the Heater climate entity, State = `heat` and `fan_only`, Type = count,
      Start = `{{ today_at() }}`, End = `{{ now() }}`.
- [ ] Create an automation from the blueprint. It shows these inputs with these defaults:
  - [ ] Check Point 1: 07:00, below 40 °F
  - [ ] Check Point 2: 08:00, below 50 °F
  - [ ] Check Point 3: blank time (the threshold's default is only used once a time is set)
  - [ ] Turn-on preset: High Heat
  - [ ] Set Temperature: 68 °F
  - [ ] Days of the week: Monday to Friday
- [ ] To test without waiting for the morning, set Check Point times a few minutes ahead. Put the defaults back after.
      Check each result in the automation's **Traces** (a skipped Check Point stops at its failed condition) and on
      the Heater's **Last Problem**.
- [ ] Make "cold" and "warm" by comparing the Shed Sensor Temperature with a threshold you set (for example
      a threshold of 90 °F for cold and 0 °F for warm), rather than waiting for the weather.

## Cases

Each case starts with the Heater off and not yet on today, unless it says otherwise. To start again after a case that
turned the Heater on, turn it off and reload the History stats helper (or test on another day).

- [ ] **Turns on when cold.** Shed Sensor Temperature below the threshold. At the Check Point time the Heater turns on
      with the chosen preset and Set Temperature, and the Heater Timer is set. It does so only at that time, not
      before or after.
- [ ] **No action when warm.** Shed Sensor Temperature at or above the threshold. At the time the trace stops at the
      temperature condition and the Heater stays off. Nothing is retried between Check Points.
- [ ] **Skip when not off.** Turn the Heater on (Low Heat, say) before the Check Point. At the time nothing is
      sent: the preset and Set Temperature stay as you set them. Repeat with Fan Only.
- [ ] **Skip for the rest of the day after the Heater was on.** Turn the Heater on and off again before the first
      Check Point (the helper counts 1). Make it cold. Neither that Check Point nor any later one turns it on.
      Switching it off yourself is respected the same way.
- [ ] **A Check Point's own turn-on ends the day.** After Check Point 1 turns it on, turn it off. Check Point 2
      doesn't turn it back on.
- [ ] **No skip after a reboot.** With the Heater off and not on today, unplug the device (or restart its ESPHome
      node) so the entity goes unavailable, then comes back as off. The helper still reads 0 and the next Check Point
      still turns the Heater on when cold.
- [ ] **Skip on an unavailable sensor, later Check Points still run.** Make the Shed Sensor Temperature unavailable
      (unplug the sensor or disable the entity) at Check Point 1 and bring it back, cold, before Check Point 2.
      Check Point 1 is skipped and Check Point 2 turns the Heater on. Repeat with `unknown`.
- [ ] **Days of the week.** Set a Check Point a few minutes ahead, cold. If today is a weekend, tick today first so
      it runs, then untick today and check the next Check Point does nothing; tick it again and the next Check Point
      turns the Heater on. If today is a weekday, untick today and check nothing happens, then tick it again and the
      next Check Point turns the Heater on.
- [ ] **Blank Check Point.** Check Point 3 with no time never fires. Give it a time and it does.
- [ ] **Window left to the device.** Set a Check Point outside the Earliest On to Latest Off window, cold. The Heater
      stays off and Last Problem says the turn-on was refused. It is not overwritten by a preset refusal.
- [ ] **Fire and forget.** The automation sends no notification and doesn't retry after a refusal.
