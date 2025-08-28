# Troubleshooting Guide

## ESP32 Crashing During Sensor Scan

If you're experiencing crashes during the sensor scanning process, here are some solutions:

### Solution 1: Use the Simple Version

We've included a simpler version of the code that doesn't scan multiple GPIO pins:

1. Use `pool_heater_monitor_simple.ino` instead of the main sketch
2. This version only uses GPIO 4 for sensors
3. Connect all your DS18B20 sensors to GPIO 4 with the pull-up resistor

### Solution 2: Modify the GPIO Pin

If GPIO 4 doesn't work, you can modify the simple version to use a different pin:

```cpp
// Change this line in pool_heater_monitor_simple.ino:
#define ONE_WIRE_BUS 4  // Change to 5, 13, 14, 15, 25, 26, 27, 32, or 33
```

### Solution 3: Check Your Wiring

Common wiring issues that can cause crashes:

1. **Missing Pull-up Resistor**: Ensure you have a 4.7kΩ resistor between VDD and DQ
2. **Power Issues**: Make sure sensors are properly powered (3.3V)
3. **Short Circuits**: Check for any shorts in your wiring
4. **Cable Length**: Long cables can cause issues - keep under 30 meters

### Solution 4: Test One Sensor at a Time

1. Disconnect all sensors
2. Connect only one sensor
3. Test if it works
4. Add sensors one by one to identify any faulty sensor

### Safe GPIO Pins for ESP32

These pins are safe to use with DS18B20 sensors:
- **GPIO 4**: Default and most commonly used
- **GPIO 5**: Alternative safe pin
- **GPIO 13, 14, 15**: Good alternatives
- **GPIO 25, 26, 27**: Also safe
- **GPIO 32, 33**: ADC pins but work fine for OneWire

### Pins to AVOID

Never use these pins for OneWire sensors:
- **GPIO 6-11**: Internal flash - will crash ESP32
- **GPIO 0**: Boot mode selection
- **GPIO 1, 3**: UART TX/RX
- **GPIO 34-39**: Input-only pins
- **GPIO 12**: Can prevent boot if pulled high

### Debug Steps

1. **Monitor Serial Output** at 115200 baud
2. **Check Power Supply**: Ensure stable 3.3V
3. **Try Different ESP32 Board**: Some boards have different pin mappings
4. **Update ESP32 Core**: Use latest Arduino ESP32 core

### If Still Crashing

1. Use the simple version (`pool_heater_monitor_simple.ino`)
2. Connect sensors to GPIO 4 only
3. Ensure proper pull-up resistor (4.7kΩ)
4. Power cycle the ESP32
5. Check serial monitor for error messages

### Testing Your Sensors

Use this simple test sketch to verify your sensors work:

```cpp
#include <OneWire.h>
#include <DallasTemperature.h>

OneWire oneWire(4);  // GPIO 4
DallasTemperature sensors(&oneWire);

void setup() {
  Serial.begin(115200);
  sensors.begin();
  
  Serial.print("Found ");
  Serial.print(sensors.getDeviceCount());
  Serial.println(" devices.");
}

void loop() {
  sensors.requestTemperatures();
  float temp = sensors.getTempCByIndex(0);
  
  Serial.print("Temperature: ");
  Serial.println(temp);
  
  delay(1000);
}
```

This will help verify your basic hardware setup is working correctly. 