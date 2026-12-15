# Heater alerts: manual acceptance checklist

Run in Home Assistant, against the real Heater. There is no automated HA harness. Some cases can also be run
against a stand-in (noted below), but the Last Problem wording only comes from the real device.
The blueprint is `blueprints/automation/heater_alerts.yaml`.

Every case below has its own trigger id. After each, open the automation's **Traces**: the run's trigger shows the
id, and a case that shouldn't notify stops at the conditions (or never triggers).

| Case | Trigger id | Fires on |
| --- | --- | --- |
| Command abandoned | `abandoned` | Last Problem changes to text containing ` abandoned: ` |
| Display unreadable | `display_unreadable` | Display readable off for 5 min, climate state not off |
| Device offline | `offline` | Climate entity unavailable for the Offline delay |
| Heater Timer not set | `timer_not_set` | Last Problem changes to `Turned off: Heater Timer could not be set (...)` |
| Turn-on at the Heater outside the window | `outside_window` | Last Problem changes to `Turned off: turned on at the Heater outside the window (...)` |

## Setup

- [ ] Import the blueprint (Settings > Automations & scenes > Blueprints > Import blueprint, with the file's URL).
- [ ] Create an automation from it. It shows these inputs and nothing else:
  - [ ] Notify target (for example `notify.mobile_app_your_phone`)
  - [ ] Heater (the climate entity)
  - [ ] Display readable (the binary sensor)
  - [ ] Last Problem (the text sensor)
  - [ ] Offline delay, defaulting to 10 minutes
- [ ] Send a test through the notify target from Developer tools > Actions, so you know the phone receives it.
- [ ] To keep waits short, set the Offline delay to 1 minute while testing. Put it back to 10 minutes after.
- [ ] Read the Heater's **Last Problem** on the device page after each case. It is what the Last Problem cases go by.

## Cases that notify

Each notification arrives once, on the notify target, titled "Shed heater".

- [ ] **Command abandoned (`abandoned`).** Ask for a turn-on from HA, then, before the press can show on the Display,
      cover the camera or block the IR transmitter so the press never shows up (or press a button at the Heater so
      the Display changes under the command). After the retries Last Problem reads like
      `Turn-on abandoned: Power not confirmed (07:00)` or `... abandoned: Display changed at the Heater (07:00)`,
      and you get a notification that includes it. The same goes for a Mode change or a temperature change.
- [ ] **Display unreadable (`display_unreadable`).** Turn the Heater on (inside the window). Cover the Display, or
      cover the lens, until Display readable goes off. Nothing yet. Five minutes later you get a notification that
      says the last state read was `heat` (or `fan_only`). Uncover it again afterwards.
- [ ] **Display unreadable while off.** With the Heater off, make the Display unreadable for over 5 minutes. No
      notification, and the trace never reaches the notify step (it stops at the condition).
- [ ] **Display readable again in time.** Make the Display unreadable with the Heater on, then restore it within
      5 minutes. No notification.
- [ ] **Device offline (`offline`).** Unplug the device (or turn off its WiFi). The climate entity goes unavailable.
      Before the Offline delay nothing is sent, after it you get a notification. Plug it back in: nothing more is
      sent. Repeat, plugging it back in before the delay is up: nothing is sent at all.
- [ ] **Heater Timer not set (`timer_not_set`).** Ask for a turn-on from HA and stop the Timer press from working
      (cover the IR transmitter after the Heater has turned on, or block the Timer button's IR). After the retries
      the device switches the Heater back off and Last Problem reads
      `Turned off: Heater Timer could not be set (07:00)`. You get a notification.
- [ ] **Turned on at the Heater outside the window (`outside_window`).** Set Earliest On and Latest Off so that the
      time now is outside the window (for example Earliest On a few hours ahead). Press Power at the Heater (or with
      its own remote). The device switches it off after a short wait and Last Problem reads
      `Turned off: turned on at the Heater outside the window (07:00)`. You get a notification. Put the window back
      afterwards.

## Cases that must not notify

- [ ] **Refused turn-on.** Outside the window, ask for a turn-on from HA (a climate turn-on). Last Problem reads
      `Turn-on refused: ...`. No notification, and the trace shows the Last Problem triggers stopping at their
      conditions. Repeat with the Clock not synced refusal (right after a reboot) if you can.
- [ ] **Morning Check refusal.** With the Morning Check set to a Check Point a few minutes ahead and the window
      closed, cold, let it fire. Last Problem records the refusal. No notification.
- [ ] **Refused preset.** Ask for a preset while the Heater is off. Last Problem reads `Preset refused: Heater is off
      (...)`. No notification.
- [ ] **Blocked command.** With the Display unreadable, ask for a Mode change. Last Problem reads
      `Command blocked: Display unreadable (...)`. No notification from it (the Display unreadable case fires
      only after 5 minutes, and only if the Heater was not off).
- [ ] **Restart does not repeat an old problem.** After a case that put something in Last Problem, restart Home
      Assistant (or reload the ESPHome integration). Nothing is sent: the old Last Problem arrives again from an
      unavailable entity and is ignored.
- [ ] **Found on after a restart.** `Turned off: found on outside the window after a restart` is not one of the
      notify cases. It is recorded in Last Problem only.

## Edge

- [ ] **Two cases at once.** Trigger two cases within a minute of each other (for example an abandoned command and
      then the Display unreadable). Both send, one after the other.
