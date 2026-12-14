# Vornado heater behaviour from the manual

Research for issue #7 (map: #6). Researched 2026-12-13.

Confidence key:
- **[Manual]**: stated in Vornado's own owner's guide (primary source).
- **[Vornado site]**: stated on vornado.com product data.
- **[Inferred]**: follows from the manual's wording or pictures but is not stated outright.
- **[Unverified]**: not in any primary source found; needs checking on the real heater.

## Sources

1. **AWRH Owner's Guide** (Vornado, © 2023, doc CL3-0737 RB V00):
   https://vornado.com/cdn/shop/files/AWRH.pdf?v=14139686005624372006
   (linked from https://www.vornado.com/pages/owner-s-guides#heaters). This is the main source.
2. **TAVH10 Owner's Guide** (Vornado, © 2024, doc CL3-0391 RE V00):
   https://vornado.com/cdn/shop/files/TAVH10.pdf?v=16998479614141796571.
   Its Controls, How to Use, Remote, Reset and Troubleshooting text is the same as the AWRH guide, word for word, except that it leaves out the wattages.
3. **vornado.com TAVH10 product page** data: https://www.vornado.com/products/tavh10-whole-room-heater-with-auto-climate
4. **vornado.com AWRH product page** data: https://www.vornado.com/products/vornado-awrh-space-heater-black
5. Used only to compare and to fill gaps, and always marked as such. VMH600 Owner's Guide (another Vornado model):
   https://images.thdstatic.com/catalog/pdfImages/90/9050dd48-2b0d-47e9-8a31-2a291862329b.pdf.
   Also a customer review on Macy's for the TAVH10:
   https://www.macys.com/shop/product/vornado-tavh10-whole-room-heater-with-auto-climate-control?ID=7419680

## Model identification

- The vornado.com TAVH10 product page lists the SKU as **`EH1-0097-06`** [Vornado site, source 3]. EH1-0097 is therefore the TAVH10 platform. The `-06` suffix is black. The `-85` suffix on our unit is probably a colour or retail-channel variant [Inferred].
- Vornado's own TAVH10 product listing uses images named `AWRH__Lifestyle_Costco-Images.jpg` and `AWRH_Front_Costco-Images.jpg` [Vornado site, source 3]. So **AWRH is the Costco-channel name for the TAVH10 design** [Inferred, strongly supported].
- The separate vornado.com "AWRH Space Heater" product lists SKU `EH1-0217-06` [Vornado site, source 4]. This suggests the AWRH name has been used on more than one EH1 part number. Our label carries both "AWRH" and "EH1-0097-85", and the AWRH and TAVH10 guides describe the same operation, so this has no practical effect on us.
- The AWRH guide's remote picture shows exactly our 5 buttons: Power, Mode (wavy lines), +, Timer, − [Manual, source 1 p.11].
- The heater is **not** the AVH10 family. AVH10 is a different product with its own guide (`AVH10-AVH30.pdf`).

## Q1. What does the wavy-lines "heat" button cycle through?

- The wavy-lines button is called **MODE**. Its choices are: **High Heat (1500 watts), Low Heat (750 watts) or Fan Only** [Manual, source 1 p.9 and p.11].
- **No separate "Auto Climate Control" mode exists.** Neither guide mentions one. "Auto Climate Control" is the marketing name for the thermostat behaviour: it "automatically adjust[s] and maintain[s] a balanced room temperature" [Vornado site, source 3]. The thermostat works in High Heat and Low Heat.
- The guide does not give the press order. Most likely it cycles High → Low → Fan Only → High, matching the order the guide lists them in and the High Heat default [Inferred / Unverified].
- **What the Display shows for each mode:** the Controls illustration shows a mode text area on the left of the LCD. "HIGH HEAT" is lit and two greyed-out lines sit below it [Manual, source 1 p.9; source 2 p.10]. Those lines are almost certainly "LOW HEAT" and "FAN ONLY", with only the active one lit [Inferred from the illustration; the small text is not readable in the PDF].
- For comparison only: the VMH600 guide says its displays show "LO", "HI" or "FA" while you cycle modes [source 5, VMH600 p.12]. The AWRH/TAVH10 guides say nothing like this. Their LCD appears to use fixed mode labels instead.
- First-use defaults: **High Heat, set temperature 75 °F** [Manual, source 1 p.10].

## Q2. Set Temperature range and step size; does +/− wrap or clamp?

- The guide only says "set thermostat to desired temperature using -/+". It gives **no range and no step size** [Manual, source 1 p.10]. The troubleshooting table mentions a "highest temperature setting" [Manual, source 1 p.15], so a maximum exists, but no value is given.
- **Minimum: about 60 °F** [Unverified]. A TAVH10 customer review says "Vornado decided to limit the low set temp to 60 degrees" (source 5, Macy's). This is a secondary source.
- **Maximum: unknown** [Unverified]. No source found.
- **Step size: unknown** [Unverified]. Probably 1 °F per press. The display shows whole degrees ("74°") [Inferred from source 1 p.9 illustration].
- **Wrap vs clamp: not documented** [Unverified]. Thermostat UIs usually clamp, but this needs checking on the heater.
- Units: hold **+ and − together for 3 seconds** to switch the display between °F and °C [Manual, source 1 p.9]. This also means a long press of both buttons is a special gesture, so automation should never send + and − at the same time.
- Display behaviour when setting the temperature: "After selecting set temperature the display will dim" [Manual, source 1 p.10].

## Q3. Heater Timer options, maximum duration, and +/− while setting

- The timer is an **auto-off** timer only, set in **one-hour steps from 0 to 12 hours**. "0" cancels it [Manual, source 1 p.10]. There is no delayed-on timer.
- **Maximum is 12 hours, so one turn-on can cover 7am–5pm (10 h).** Setting the timer to 10 would switch the heater off at 5pm. Note that the timer switches the heater *off*. It cannot switch it *on* at 7am.
- **Yes, + and − change the timer while it is being set:** "Touch [Timer] or -/+ to select amount of time in one-hour intervals, up to 12 hours" [Manual, source 1 p.10]. While the timer value is flashing, +/− therefore adjust hours, not Set Temperature.
- Sequence [Manual, source 1 p.10]:
  1. Press Timer. **"0" flashes** on the display.
  2. Press Timer or +/− to choose hours (1–12).
  3. "Timer will set after five seconds of making selection."
  4. While running, "remaining amount of time before heater powers off counts down on display."
  5. Pressing Timer while it runs makes the remaining time flash. Pressing Timer **a second time cancels** the timer.
- Whether pressing Timer past 12 wraps to 0 or stops at 12 is not documented [Unverified].
- Implication for automation: the first Timer press while a timer is running only *shows* the remaining time. The second press cancels it. One IR "Timer" press is therefore not idempotent.

## Q4. Display segments and icons; what it shows when on, off and idle

From the Controls illustration and text [Manual, source 1 p.9; source 2 p.10]:

- **Top line (large digits):** room temperature, e.g. "72", with a "°" and a **"ROOM TEMP"** label.
- **Left of the top line:** mode text, **"HIGH HEAT"** (plus, per Q1, probably "LOW HEAT" / "FAN ONLY") [the other two labels are Inferred].
- **Bottom line (small):** a **clock icon** and timer hours (e.g. "6"), then the set temperature (e.g. "74") with "°" and a **"SET TEMP"** label.
- **Power indicator light** (separate from the LCD, at the bottom front): "The red light illuminates to indicate the heater is On." The **IR receiver lens is inside this light** [Manual, source 1 p.9, p.11].
- The guides mention no separate "heat on" or "element active" icon. The issue's "heat icons" are probably the mode labels above [Inferred]. Confirm on the real unit.
- **On:** "The LCD Display illuminates when powered on and as settings are adjusted" [Manual].
- **Idle (on, no input):** the display "dims after 20 seconds of inactivity" [Manual]. It dims rather than turning off.
- **Powering off:** cool-down. "The heating element turns off and the fan exhausts remaining heat. During Cool Down, the display counts down from eight, then powers off completely" [Manual, source 1 p.10]. So the heater stays electrically "on" for about 8 seconds after an Off press.
- **Off:** the guide says the unit "powers off completely". The display is presumably blank and the red light off [Inferred].

## Q5. Power loss: does it come back off or on? Does it remember Set Temperature?

- The guide has no explicit "power failure" section.
- **Comes back OFF** [Inferred, strong]. The Reset procedure is: unplug → wait → "Plug in power cord … Touch Power button On. Your Vornado Heater should now function normally **and return to last stored setting**" [Manual, source 1 p.14]. After tip-over: "Touch Power button and heater will return to last stored setting" [Manual, source 1 p.8]. Both say a Power press is needed after power is restored. The heater does not auto-resume.
- **Remembers settings** [Manual, for the reset/unplug case]. "Last stored setting" covers mode and (by inference) set temperature, and holds across an unplug. "Default settings **upon first use** will be High Heat and set temperature of 75 degrees" [Manual, source 1 p.10] also implies the settings are stored afterwards.
- Whether the *timer* is remembered after power loss is not documented. Probably not, since the timer is a countdown [Unverified].
- Whether the °F/°C choice survives an unplug is not documented [Unverified].

## Q6. Does the first button press while off do anything other than power?

- **Not documented.** The guide always starts with "Touch the power button and select Mode…" [Manual, source 1 p.10]. Nothing says Mode, +/−, or Timer do anything while the unit is off [Unverified].
- The most likely behaviour is that non-Power buttons are ignored while off [Inferred / Unverified]. Test on the heater: with the unit off, press each non-Power remote button once and watch the LCD and red light.
- There is also no documented "wake the display" first press when on and dimmed. Whether the first press on a dimmed display only wakes it (without acting) is not stated [Unverified]. This matters for IR automation and should be tested.

## Other facts useful for the ESPHome build

- The remote is IR and needs line-of-sight to the receiver in the red power indicator light [Manual, source 1 p.11]. "The remote control functions are the same as the control panel on the heater" [Manual].
- Remote battery: CR2025 [Manual].
- Safety shut-offs (overheat, tip-over > 10°) cut power. Recovery needs a Power press after the reset [Manual, source 1 p.8, p.14]. Automation cannot tell this apart from "off" without feedback.
- Vornado warns: "Do not use this heater with a timer designed to automatically turn the unit on or off, as this may accidentally disable the heater's thermal cutout safety feature" [Manual, source 1 p.6]. This refers to mains plug-in timers that cut power. Turning the heater on and off through its own IR remote keeps its internal controls in charge, which is a different case.

## Open items to test on the real heater

1. Mode cycle order and exact LCD mode labels.
2. Set Temperature min/max (°F and °C), step, and clamp vs wrap.
3. Timer: what happens pressing Timer/+ past 12, and − below 0.
4. Whether non-Power buttons do anything while off, and whether the first press on a dimmed display is swallowed.
5. After unplug/replug: confirm it comes up off, and which settings (mode, set temp, °F/°C, timer) persist.
