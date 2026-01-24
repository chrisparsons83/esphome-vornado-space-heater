# Vornado Space Heater Control with ESPHome

Control your Vornado space heater using an ESP32, IR blaster, and temperature sensor, integrated with Home Assistant.

## Hardware Required

1. **ESP32 Development Board** (e.g., ESP32-DevKitC)
2. **IR Receiver Module** (e.g., VS1838B, TSOP4838) - for capturing codes
3. **IR Transmitter LED** (e.g., IR LED 940nm with NPN transistor)
4. **Temperature/Humidity Sensor**:
   - DHT22 (recommended) or DHT11
   - OR BME280 (I2C)
5. **Resistors**:
   - 220Ω resistor for IR LED
   - 10kΩ pull-up resistor for DHT sensor (if needed)
6. **Vornado Space Heater with IR Remote**

## Wiring Diagram

### IR Receiver (for capturing codes)
```
VS1838B / TSOP4838:
- VCC  → ESP32 3.3V
- GND  → ESP32 GND
- OUT  → ESP32 GPIO14 (or change in config)
```

### IR Transmitter (for controlling heater)
```
IR LED Circuit (with NPN transistor like 2N2222):
ESP32 GPIO4 → 1kΩ resistor → Transistor Base
Transistor Collector → IR LED Anode (+)
Transistor Emitter → GND
IR LED Cathode (-) → 220Ω resistor → ESP32 3.3V
```

### DHT22 Temperature/Humidity Sensor
```
DHT22:
- VCC (pin 1) → ESP32 3.3V
- DATA (pin 2) → ESP32 GPIO5
- NC (pin 3) → Not connected
- GND (pin 4) → ESP32 GND
(Optional: 10kΩ pull-up resistor between VCC and DATA)
```

## Getting Started

Before capturing IR codes, you need to set up your development environment and prepare your ESP32.

### Prerequisites

1. **Install ESPHome** (if not already installed):
   ```bash
   pip install esphome
   ```

2. **Set up your secrets file**:
   ```bash
   cp secrets.yaml.example secrets.yaml
   ```

   Edit `secrets.yaml` with your WiFi credentials and generate an API encryption key:
   ```yaml
   wifi_ssid: "YourActualSSID"
   wifi_password: "YourActualPassword"
   api_encryption_key: "GENERATE_WITH_COMMAND_BELOW"
   ota_password: "ChooseAPassword"
   ap_password: "ChooseAPassword"
   ```

   Generate a secure API encryption key:
   ```bash
   openssl rand -base64 32
   ```

   Copy the output and paste it as the value for `api_encryption_key` in your `secrets.yaml` file.

3. **Wire up your IR receiver** (for capturing codes):
   - Connect the IR receiver module to your ESP32 as shown in the wiring diagram above
   - You can add the IR transmitter and temperature sensor later
   - For now, just the receiver is enough to get started

4. **Connect your ESP32 to your computer**:
   - Use a USB cable to connect your ESP32 to your computer
   - The ESP32 should power on (you may see an LED light up)
   - Your computer should detect it as a serial device

### First Flash

Now you'll flash the ESPHome configuration to your ESP32 for the first time:

1. **Compile and upload** (this will take a few minutes the first time):
   ```bash
   esphome run vornado-heater.yaml
   ```

2. **Select the USB port** when prompted (usually something like `/dev/ttyUSB0` on Linux or `COM3` on Windows)

3. **Wait for the upload to complete** - you'll see progress messages as it compiles and uploads

4. Once complete, your ESP32 should connect to your WiFi network

## Step 1: Capture IR Codes from Your Vornado Remote

This is the most important step! You need to capture the IR codes that your Vornado remote sends.

### Using ESPHome to Capture Codes

1. **Open the logs** to see IR codes being received:
   ```bash
   esphome logs vornado-heater.yaml
   ```

   You can now view logs over WiFi - no USB cable needed (but USB still works too)

2. **Point your Vornado remote at the IR receiver** and press each button you want to capture:
   - Power button
   - Temperature Up
   - Temperature Down
   - Fan speed (if applicable)
   - Mode buttons (heat/fan)
   - Any other buttons you want to use

3. **Copy the IR codes** from the logs. You'll see output like:
   ```
   [12:34:56][D][remote.raw:041]: Received Raw:
   [12:34:56][D][remote.raw:183]:   Code: [4500, -4500, 550, -1650, 550, -550, ...]
   ```

4. **Save each code** - label them by button name (power, temp_up, temp_down, etc.)

### Method 2: Using Arduino IRremote Library

If ESPHome doesn't decode your remote, you can use Arduino:

1. Install IRremote library in Arduino IDE
2. Load the `IRrecvDumpV2` example sketch
3. Point remote at receiver and press buttons
4. Copy the raw codes from Serial Monitor

## Step 2: Add IR Codes to Configuration

Once you have the IR codes, edit `vornado-heater.yaml`:

1. Find the button sections:
   ```yaml
   button:
     - platform: template
       name: "Heater Power"
       on_press:
         - remote_transmitter.transmit_raw:
             code: []  # Add your code here
   ```

2. Replace the empty `code: []` with your captured codes:
   ```yaml
   button:
     - platform: template
       name: "Heater Power"
       on_press:
         - remote_transmitter.transmit_raw:
             code: [4500, -4500, 550, -1650, 550, -550, ...]
   ```

3. Repeat for all buttons you want to use

## Step 3: Configure Your Hardware Pins

Update the GPIO pins in `vornado-heater.yaml` to match your wiring:

```yaml
remote_receiver:
  pin: GPIO14  # Change to your IR receiver pin

remote_transmitter:
  pin: GPIO4   # Change to your IR transmitter pin

sensor:
  - platform: dht
    pin: GPIO5  # Change to your DHT sensor pin
```

## Step 4: Complete Your Hardware Setup

Once you have the IR codes, you can finish wiring your hardware:

1. **Wire the IR transmitter** following the wiring diagram above
2. **Wire the temperature sensor** (DHT22 or BME280)
3. **Double-check all connections** before powering on

## Step 5: Update and Reflash

After updating your configuration with IR codes and verifying your wiring:

1. **Flash the updated configuration**:
   ```bash
   esphome run vornado-heater.yaml
   ```

2. If already connected to WiFi, you can update wirelessly (OTA - Over The Air)

## Step 6: Add to Home Assistant

1. In Home Assistant, go to **Settings** → **Devices & Services**
2. ESPHome should auto-discover your device
3. Click **Configure** and enter the encryption key from the logs
4. Your heater controls and temperature sensor will appear as entities

## Step 7: Configure Automations

The ESPHome configuration includes automatic control that:
- Only runs during morning hours (6 AM - 9 AM)
- Turns heater ON when temp drops below target - hysteresis
- Turns heater OFF when temp reaches target
- Can be enabled/disabled via "Auto Heater Control" switch

### Customize the automation:

1. **Adjust time range** in `vornado-heater.yaml`:
   ```cpp
   if (!time.is_valid() || time.hour < 6 || time.hour >= 9) {
   ```
   Change `6` and `9` to your preferred hours

2. **Set target temperature** in Home Assistant or via the config

3. **Enable auto control** by turning on the "Auto Heater Control" switch

## Testing

1. **Test temperature sensor**: Check Home Assistant for temperature readings
2. **Test IR transmitter**: Use the button entities in Home Assistant to control heater
3. **Test automation**:
   - Set target temperature above current temp
   - Enable "Auto Heater Control" switch
   - Wait for the interval (60 seconds) during morning hours

## Troubleshooting

### IR codes not being captured
- Check IR receiver wiring
- Ensure receiver is facing the remote
- Try different distances (10-30cm)
- Check logs for any IR activity

### IR transmitter not working
- Verify transistor wiring (if using one)
- Check IR LED polarity (shorter leg is cathode/-)
- Test with phone camera (IR LED will appear purple/white)
- Increase carrier duty cycle to 50%

### Temperature sensor not working
- Check DHT22 wiring and pull-up resistor
- Try different GPIO pin
- Verify sensor model (DHT22 vs DHT11)
- Check update_interval isn't too short

### Heater state tracking
- The configuration uses a template binary sensor for tracking
- You may need to add logic to determine actual heater state
- Consider adding a power monitoring sensor

## Safety Notes

⚠️ **IMPORTANT SAFETY WARNINGS** ⚠️

1. **Never leave space heaters unattended**
2. **Test automations thoroughly** before relying on them
3. **Add failsafes**: Maximum run time, temperature limits
4. **Monitor for failures**: Set up alerts if temperature gets too high/low
5. **Physical safety**: Ensure heater has proper clearance and safety features
6. **Backup controls**: Keep remote accessible for manual override

## Advanced Features (To Add)

- **Power monitoring**: Track actual heater power consumption
- **Multiple time windows**: Different temps for different times
- **Presence detection**: Only heat when someone's home
- **Weather integration**: Adjust based on outdoor temperature
- **Energy cost tracking**: Monitor heating costs
- **Safety shutoff**: Maximum runtime limits

## References

- [ESPHome Remote Transmitter](https://esphome.io/components/remote_transmitter.html)
- [ESPHome Remote Receiver](https://esphome.io/components/remote_receiver.html)
- [ESPHome DHT Sensor](https://esphome.io/components/sensor/dht.html)
- [Home Assistant ESPHome Integration](https://www.home-assistant.io/integrations/esphome/)

## Contributing

Found an issue or have improvements? Feel free to open a pull request!

## License

See LICENSE file for details.
