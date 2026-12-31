# Glossary

**Heater**: The Vornado space heater in the shed, a TAVH10 (sold at Costco as the AWRH, label EH1-0097-85). It is controlled only through its IR remote codes.

**Display**: The heater's front LCD. While the heater is on it is backlit and readable, brightly for about 20 s after a press and then dimmed to about half. While it is off it is completely blank. Between the two is the Countdown.

**Countdown**: The 9 seconds or so after the Heater is switched off, when the Display stays lit but shows only a single digit counting down from 8, then goes blank. The Heater counts as off during it.

**Mode**: The Heater's heat setting: High Heat, Low Heat or Fan Only. The wavy-lines button steps Low Heat → High Heat → Fan Only, then back to Low Heat. Not a fan speed.
_Avoid_: Fan speed, heat level

**Room Temperature**: The shed's current air temperature, as Home Assistant reports it. While the Display shows a Display Temperature it is that; while the Heater is off, the Countdown included, it is the Shed Sensor Temperature, and so it is while the Display can't be read. It can read falsely warm right after turn-off, which is accepted.

**Display Temperature**: The Heater's own room-temperature reading (large digits on the Display). Available only while the Display is lit.
_Avoid_: Room Temperature (for this reading specifically)

**Shed Sensor Temperature**: The reading from the controller's own temperature sensor, mounted on the Heater. Always available, but it reads high while the Heater runs and for a while after, so it is trusted only once the Heater has been off for hours. The Morning Check uses it.

**Shed Humidity**: The shed's relative humidity, from the same sensor as the Shed Sensor Temperature. Like that reading, it is trustworthy only once the Heater has been off for a while: it reads low while the Heater warms the sensor.

**Set Temperature**: The target temperature the Heater is holding, shown on the Display's lower line and changed with the + / − buttons, from 60 to 90 °F. It has none in Fan Only Mode.

**Heater Timer**: The Heater's own auto-off countdown, 1 to 12 hours, shown on the Display. It can only turn the Heater off, never on. Always set on a remote turn-on, so the Heater shuts itself off even if Home Assistant or WiFi fails. The Timer button starts setting it from 0, and each further press adds an hour. While it runs, one press opens it for changing, with the hours flashing, and a second press then cancels it.

**Latest Off**: The time of day by which the Heater must be off. Every remote turn-on sets the Heater Timer to run out no later than Latest Off, and the controller also switches the Heater off at Latest Off itself.

**Earliest On**: The time of day before which the Heater may not run. Together with Latest Off it bounds the window in which the Heater may be on. Outside that window, turn-ons are refused, and the controller switches the Heater off if something else turns it on.

**Morning Check**: The series of Check Points that turns the Heater on if the shed is cold, on the mornings of its chosen days (normally Monday to Friday). It turns the Heater on at most once a day, and it is finished for the day once the Heater has been on at all, whoever turned it on.
_Avoid_: Cold-check automation

**Check Point**: A time of day paired with a cold threshold. If, at that time, the Heater is off and the Shed Sensor Temperature is below the threshold, the Heater is turned on. Later Check Points usually have higher thresholds, so a colder shed starts warming earlier.

**Region offset**: The whole-pixel shift, X and Y, of every region of the Display's map in the camera frame, for a camera that has slid. Held on the device in two number entities, within 20 px of zero, and kept across reboots. The device sets it itself when it realigns the Display (see Last Problem). It is set back to 0 when the map is re-tuned.
_Avoid_: Offset (on its own)

**Last Problem**: Why the last command from Home Assistant didn't work, and when, as one short line. It also says why the controller switched the Heater off by itself, other than at Latest Off. A realignment, when the device moved the Region offset after the camera slid ("Realigned: offset +6, −3"), is also recorded here. It isn't a failure, so it doesn't notify. Its wording keeps four kinds of failure apart: a command *abandoned* part-way (a press that never showed up, a Display changed at the Heater), a request *refused* (the Heater can't do it now, such as a preset while off or a turn-on outside the window), a command *blocked* (the Display can't be read, other than a Blind Off), and the Heater *turned off* (no Heater Timer could be set, it was turned on at the Heater outside the window, or it was found on outside the window after a restart). The Heater alerts blueprint matches on it.

**Heater State**: What Home Assistant must know to stay in sync: on/off, Set Temperature, Mode, and Heater Timer, as read from the Display rather than assumed from commands sent.

**In Sync**: Home Assistant's view of the Heater State matches the Display, including after changes made at the Heater or with its physical remote.

**Blind Off**: Switching the Heater off while the Display is lit but can't be read. It is judged only by the backlight: the device waits out a possible Countdown, presses Power once, and the Off has worked if the Display goes dark. It is never retried. It is the only command not blocked while the Display can't be read, and the Off at Latest Off uses it too.
