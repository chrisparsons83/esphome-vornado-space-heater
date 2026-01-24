# Quick Start Guide - Vornado Heater Control

Follow these steps to get your Vornado heater control up and running quickly.

## 🎯 Quick Setup (30 minutes)

### Phase 1: Capture IR Codes (15 min)

**Goal**: Get the IR codes from your Vornado remote

1. **Wire up IR receiver only** (temporarily):
   ```
   VS1838B → ESP32
   ─────────────────
   VCC → 3.3V
   GND → GND
   OUT → GPIO14
   ```

2. **Flash minimal config**:
   ```bash
   esphome run vornado-heater.yaml
   ```

3. **Watch logs and press buttons**:
   ```bash
   esphome logs vornado-heater.yaml
   ```

4. **Press each button on your Vornado remote**:
   - ⚡ Power
   - 🔺 Temperature Up
   - 🔻 Temperature Down
   - 🌀 Fan Speed (if available)
   - Any other buttons you use

5. **Copy the codes** - you'll see lines like:
   ```
   [D][remote.raw:041]: Received Raw:
   [D][remote.raw:183]:   Code: [4500, -4500, 550, -1650, ...]
   ```

   Save each code in a text file with labels:
   ```
   POWER: [4500, -4500, 550, -1650, ...]
   TEMP_UP: [4500, -4500, 560, -1640, ...]
   TEMP_DOWN: [4500, -4500, 570, -1630, ...]
   ```

### Phase 2: Complete the Hardware (10 min)

1. **Add IR transmitter** (to send commands):
   - Connect IR LED through transistor to GPIO4
   - See full wiring in README.md

2. **Add temperature sensor**:
   - Connect DHT22 to GPIO5
   - Add 10kΩ pull-up resistor if needed

### Phase 3: Configure and Test (5 min)

1. **Edit vornado-heater.yaml**:
   - Replace empty `code: []` with your captured codes
   - Update GPIO pins if different
   - Configure your sensor type (DHT22/DHT11/BME280)

2. **Set up secrets.yaml**:
   ```bash
   cp secrets.yaml.example secrets.yaml
   ```

   Generate an API encryption key:
   ```bash
   openssl rand -base64 32
   ```

   Edit secrets.yaml with your values:
   ```yaml
   wifi_ssid: "YourWiFi"
   wifi_password: "YourPassword"
   api_encryption_key: "PASTE_GENERATED_KEY_HERE"
   ota_password: "YourOTAPassword"
   ap_password: "YourAPPassword"
   ```

3. **Re-flash**:
   ```bash
   esphome run vornado-heater.yaml
   ```

4. **Test in Home Assistant**:
   - Settings → Devices → ESPHome
   - Find your device and add it
   - Test the buttons to control your heater

## 🧪 Testing Checklist

- [ ] Temperature sensor shows current room temp
- [ ] "Heater Power" button toggles heater on/off
- [ ] "Heater Temp Up" increases heater temperature
- [ ] "Heater Temp Down" decreases heater temperature
- [ ] Can see all controls in Home Assistant
- [ ] Auto control switch appears in Home Assistant

## 🎛️ Using Auto Control

Once everything works:

1. **Set your target temperature** (e.g., 20°C)
2. **Set hysteresis** (e.g., 1°C to prevent rapid cycling)
3. **Enable "Auto Heater Control" switch**
4. **Adjust morning hours** if needed (default: 6 AM - 9 AM)

The system will:
- Turn heater ON when: `temp < (target - hysteresis)` during morning hours
- Turn heater OFF when: `temp >= target`

## 🚨 First-Time Use Safety

**Before leaving it unattended**:
1. ✅ Test all buttons manually
2. ✅ Watch it through one full heating cycle
3. ✅ Verify it actually turns OFF when target is reached
4. ✅ Ensure heater has proper clearance
5. ✅ Keep remote nearby for manual override
6. ✅ Set up Home Assistant alerts for failures

## 🐛 Common Issues

**"No IR codes appearing in logs"**
- Check IR receiver wiring
- Make sure you're in the logs (`esphome logs vornado-heater.yaml`)
- Try remote closer to receiver (10-20cm)

**"IR transmitter doesn't control heater"**
- Verify codes are correctly pasted (no line breaks)
- Check IR LED wiring and polarity
- Test LED with phone camera (should see purple glow)
- Try adjusting `carrier_duty_percent`

**"Temperature sensor shows 'nan' or no reading"**
- Check wiring and pull-up resistor
- Verify `model:` matches your sensor (DHT22 vs DHT11)
- Try a different GPIO pin

**"Heater doesn't stay in sync"**
- Most IR heaters don't provide feedback
- You may need to assume state or add power monitoring
- Consider adding a "reset" routine on ESP boot

## 📚 Next Steps

Once basic control works:
1. Fine-tune automation schedule
2. Add Home Assistant dashboard cards
3. Set up alerts and notifications
4. Consider adding safety features (max runtime, high temp shutoff)
5. Add presence detection to only heat when home

## 💡 Pro Tips

- **Label your IR codes**: Keep a text file with all captured codes
- **Test during the day first**: Don't wait for a cold morning
- **Start with manual control**: Get comfortable before enabling auto mode
- **Monitor logs initially**: Watch for unexpected behavior
- **Keep it simple**: Get basic on/off working before complex automations

## Need Help?

Check the full README.md for detailed instructions and troubleshooting.
