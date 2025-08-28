# Pool Heater Monitor for ESP32

This Arduino project monitors pool heater temperatures using DS18B20 sensors and water flow rates using hall effect flow sensors, then sends the data to a backend server.

## Features

- Reads temperature from up to 4 DS18B20 sensors
- **NEW: Monitors water flow** from 3 hall effect flow sensors
- **NEW: Automatic multi-GPIO scanning** - searches multiple pins for sensors
- **NEW: Elaborate sensor detection** with detailed diagnostics
- Connects to WiFi automatically
- POSTs sensor data to a configurable backend endpoint
- Provides a local web interface to view current temperatures and flow rates
- Exposes a JSON API endpoint for current readings
- Allows runtime configuration of the backend URL
- Periodic automatic sensor rescanning every 5 minutes
- Tracks total water volume through each flow sensor

## Hardware Requirements

- ESP32 development board
- 4x DS18B20 temperature sensors
- 1x YF-DN32-S Water Flow Sensor (1.25" DN32)
- 2x YF-G1 DN25 Hall Water Flow Sensors (1" DN25)
- 4.7kΩ pull-up resistor (for DS18B20 sensors)
- Jumper wires

## Wiring

### Temperature Sensors (DS18B20)

Connect the DS18B20 sensors to your ESP32:

```
DS18B20 Sensors     ESP32
---------------     -----
VDD (Red)      -->  3.3V
GND (Black)    -->  GND
DQ (Yellow)    -->  GPIO 4 (or any other safe GPIO)
```

**Important:** Connect a 4.7kΩ resistor between VDD and DQ lines (pull-up resistor).

All DS18B20 sensors can be connected in parallel on the same data line (OneWire bus).

### Flow Sensors

Connect the flow sensors to your ESP32:

```
Flow Sensor          ESP32       Purpose
-----------          -----       -------
YF-DN32-S
- Red (VCC)     -->  5V         Pool flow measurement
- Black (GND)   -->  GND
- Yellow (OUT)  -->  GPIO 18

YF-G1 #1
- Red (VCC)     -->  5V         Boiler circuit flow
- Black (GND)   -->  GND
- Yellow (OUT)  -->  GPIO 19

YF-G1 #2
- Red (VCC)     -->  5V         Heat exchanger flow
- Black (GND)   -->  GND
- Yellow (OUT)  -->  GPIO 21
```

**Note:** Flow sensors typically need 5V power but output 3.3V compatible signals.

### Supported GPIO Pins

The system automatically scans the following GPIO pins for temperature sensors:
- 4, 5, 13, 14, 15, 25, 26, 27, 32, 33

Flow sensors use fixed pins:
- GPIO 18: Pool flow (YF-DN32-S)
- GPIO 19: Boiler circuit flow (YF-G1)
- GPIO 21: Heat exchanger flow (YF-G1)

These pins have been carefully selected to avoid ESP32 crashes. The following pins are NOT scanned:
- GPIO 0: Boot mode pin
- GPIO 1, 3: UART pins (TX/RX)
- GPIO 2: Often connected to onboard LED
- GPIO 6-11: Connected to internal flash (will crash ESP32)
- GPIO 12: Boot fail if pulled high
- GPIO 34-39: Input-only pins (cannot be used for OneWire)

## Software Setup

### Using PlatformIO (Recommended)

1. Install [PlatformIO](https://platformio.org/)
2. Clone or download this project
3. Open the project folder in PlatformIO
4. Build and upload to your ESP32

### Using Arduino IDE

1. Install the [Arduino IDE](https://www.arduino.cc/en/software)
2. Add ESP32 board support:
   - Go to File → Preferences
   - Add to Additional Board Manager URLs: `https://raw.githubusercontent.com/espressif32/arduino-esp32/gh-pages/package_esp32_index.json`
   - Go to Tools → Board → Board Manager, search for "esp32" and install
3. Install required libraries via Library Manager:
   - OneWire by Paul Stoffregen
   - DallasTemperature by Miles Burton
   - ArduinoJson by Benoit Blanchon
4. Select your ESP32 board (e.g., "ESP32 Dev Module")
5. Upload the sketch

## Configuration

1. **Backend URL**: Update the `backendUrl` variable in the code to point to your backend endpoint:
   ```cpp
   String backendUrl = "http://192.168.0.174:8000/data";
   ```

2. **WiFi Credentials**: The WiFi credentials are already set in the code:
   - SSID: `FTTH_CR1527`
   - Password: `5knazfibWon7`

3. **Flow Sensor Calibration**: Adjust the calibration factors if needed:
   ```cpp
   const float FLOW_CALIBRATION_POOL = 2.5;       // Pulses per liter for YF-DN32-S
   const float FLOW_CALIBRATION_BOILER = 4.5;     // Pulses per liter for YF-G1
   const float FLOW_CALIBRATION_EXCHANGER = 4.5;  // Pulses per liter for YF-G1
   ```

## Usage

1. After uploading, open the Serial Monitor (115200 baud)
2. The ESP32 will:
   - Connect to WiFi
   - Initialize flow sensors
   - Scan all supported GPIO pins for temperature sensors
   - Display detailed information about found sensors
   - Show the web interface URL
3. The web interface URL will be printed in the format:
   ```
   =================================
   Web interface available at: http://192.168.1.xxx
   =================================
   ```

## Web Interface

The local web server provides:

- **Main page** (`http://[ESP32-IP]/`): Shows all sensor readings with auto-refresh
  - Temperature sensors with current readings
  - Flow sensors with flow rate (L/min) and total volume (L)
- **API endpoint** (`http://[ESP32-IP]/api`): Returns current readings as JSON
- **Configuration** (`http://[ESP32-IP]/config`): Update backend URL without re-uploading code
- **Force Rescan** (`http://[ESP32-IP]/scan`): Manually trigger a temperature sensor scan
- **Reset Flow Totals** (`http://[ESP32-IP]/reset_flow`): Reset accumulated flow volumes

## JSON Data Format

The sensor data is posted to the backend in this format:
```json
{
  "temperatures": [
    {"addr": "28ff1234567890ab", "temp": 25.5},
    {"addr": "28ff2345678901bc", "temp": 26.0},
    {"addr": "28ff3456789012cd", "temp": 25.8},
    {"addr": "28ff4567890123de", "temp": 26.2}
  ],
  "flow": {
    "pool_rate": 15.2,
    "boiler_rate": 12.5,
    "exchanger_rate": 10.8,
    "pool_total": 1520.5,
    "boiler_total": 1250.3,
    "exchanger_total": 1080.7
  }
}
```

Where:
- `addr`: Unique 64-bit address of the DS18B20 sensor (in hex)
- `temp`: Temperature in Celsius (float)
- `*_rate`: Flow rate in liters per minute (float)
- `*_total`: Total volume in liters since last reset (float)

## Flow Sensor Details

### YF-DN32-S (Pool Flow)
- Pipe diameter: DN32 (1.25")
- Typical calibration: ~2.5 pulses per liter
- Measures water flow to the swimming pool

### YF-G1 (Boiler Circuit & Heat Exchanger)
- Pipe diameter: DN25 (1")
- Typical calibration: ~4.5 pulses per liter
- One measures total boiler circuit flow
- One measures flow through heat exchanger only

### Calibration
Flow sensors may need calibration. To calibrate:
1. Reset flow totals
2. Run a known volume of water through the sensor
3. Calculate: `calibration_factor = pulse_count / volume_in_liters`
4. Update the calibration constants in the code

## Timing

- Temperature readings: Every 10 seconds
- Flow rate calculation: Every second
- Backend POST: Every 1 second (high frequency monitoring)
- Web interface refresh: Every 5 seconds
- Automatic sensor rescan: Every 5 minutes

**Note**: The 1-second posting interval provides real-time monitoring but will generate significant data volume. Consider adjusting based on your monitoring needs and storage capacity.

## Troubleshooting

### Serial Monitor Output

The serial monitor provides detailed diagnostics:
- Shows scanning progress for each GPIO pin
- Displays sensor addresses and types
- Reports invalid readings with specific error reasons
- Shows HTTP response codes for backend communication
- Displays flow rates when water is flowing

### Common Issues

1. **No temperature sensors found**: 
   - Check wiring and ensure the pull-up resistor is connected
   - Try different GPIO pins
   - Check the serial monitor for the scan results

2. **No flow readings**:
   - Ensure flow sensors have 5V power
   - Check signal wire connections
   - Verify water is actually flowing through the sensor
   - Check serial monitor for pulse counts

3. **Incorrect flow readings**:
   - Adjust calibration factors
   - Ensure proper sensor orientation (arrow shows flow direction)
   - Check for air bubbles in the pipe

4. **WiFi connection fails**: 
   - Verify SSID and password
   - Check signal strength

5. **Backend POST fails**: 
   - Ensure the backend URL is correct
   - Check if the backend is accessible from your network

## Pin Reference

### Temperature Sensors
- Default OneWire Data Bus: GPIO 4
- Alternative pins automatically scanned: 5, 13, 14, 15, 25, 26, 27, 32, 33

### Flow Sensors (Fixed pins)
- Pool Flow (YF-DN32-S): GPIO 18
- Boiler Circuit Flow (YF-G1): GPIO 19
- Heat Exchanger Flow (YF-G1): GPIO 21

## License

This project is provided as-is for monitoring pool heater temperatures and flow rates. 