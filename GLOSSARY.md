# Glossary

**Heater**: The Vornado space heater in the shed, a TAVH10 (sold at Costco as the AWRH, label EH1-0097-85). It is controlled only through its IR remote codes.

**Display**: The heater's front LCD. While the heater is on it is backlit and readable. While it is off it is completely blank. A blank Display means the Heater is off, but a lit one does not always mean on: it stays lit for an 8-second countdown after the Heater is switched off.

**Mode**: The Heater's heat setting: High Heat, Low Heat or Fan Only. The wavy-lines button steps Low Heat → High Heat → Fan Only, then back to Low Heat. Not a fan speed.
_Avoid_: Fan speed, heat level

**Room Temperature**: The shed's current air temperature. Shown on the Display (large digits) only while the Heater is on, so it must also come from a separate source while the Heater is off.

**Set Temperature**: The target temperature the Heater is holding, shown on the Display's lower line and changed with the + / − buttons, from 60 to 90 °F. It has none in Fan Only Mode.

**Heater Timer**: The Heater's own auto-off countdown, 1 to 12 hours, shown on the Display. It can only turn the Heater off, never on. Always set on a remote turn-on, so the Heater shuts itself off even if Home Assistant or WiFi fails.

**Heater State**: What Home Assistant must know to stay in sync: on/off, Set Temperature, Mode, and Heater Timer, as read from the Display rather than assumed from commands sent.

**In Sync**: Home Assistant's view of the Heater State matches the Display, including after changes made at the Heater or with its physical remote.
