# Pin Mapping for Pool Monitor with Matrix Display

## Pin Remapping Summary

To integrate the 2x 64x64 LED matrix display with the pool heater monitor, the following pin changes were made:

### Temperature Sensors (DS18B20)
- **OLD**: GPIO 4 (OneWire data)
- **NEW**: GPIO 33 (OneWire data)
- **Reason**: GPIO 4 needed for matrix display LAT pin

### Flow Sensors  
- **Pool Flow (YF-DN32-S)**
  - OLD: GPIO 18 (interrupt capable)
  - NEW: GPIO 36 (input-only, polling mode)
  - Reason: GPIO 18 needed for matrix display

- **Boiler Flow (YF-G1)**
  - OLD: GPIO 19 (interrupt capable)
  - NEW: GPIO 39 (input-only, polling mode)
  - Reason: Keep pins consistent

- **Heat Exchanger Flow (YF-G1)**
  - OLD: GPIO 21 (interrupt capable)
  - NEW: GPIO 35 (input-only, polling mode)
  - Reason: Keep pins consistent

### Pressure Sensor
- **OLD**: GPIO 14 (analog input)
- **NEW**: GPIO 34 (analog input)
- **Reason**: GPIO 14 needed for matrix display R2 pin

### Thermocouple (MAX31855) - DISABLED
- **OLD**: GPIO 12 (DO), GPIO 13 (CLK), GPIO 14 (CS)
- **NEW**: Disabled completely
- **Reason**: All three pins needed for matrix display (G2, B2, R2)

## Matrix Display Pin Usage

The 2x 64x64 LED matrix display uses the following pins:

| Function | GPIO | Notes |
|----------|------|-------|
| R1       | 25   | Red data for upper half |
| G1       | 26   | Green data for upper half |
| B1       | 27   | Blue data for upper half |
| R2       | 14   | Red data for lower half |
| G2       | 12   | Green data for lower half |
| B2       | 13   | Blue data for lower half |
| A        | 23   | Row select bit 0 |
| B        | 22   | Row select bit 1 |
| C        | 5    | Row select bit 2 |
| D        | 17   | Row select bit 3 |
| E        | 32   | Row select bit 4 |
| LAT      | 4    | Latch pin |
| OE       | 15   | Output enable |
| CLK      | 2    | Clock pin |

## Trade-offs

1. **Flow Sensors**: Moved to input-only pins (36, 39, 35), requiring polling instead of interrupts. This may slightly reduce accuracy at very high flow rates.

2. **Thermocouple Disabled**: The chimney temperature monitoring via MAX31855 thermocouple is disabled to free up pins for the display.

3. **Pull-up Resistor**: The 4.7kΩ pull-up resistor for DS18B20 sensors must now be connected between 3.3V and GPIO 33.

## Wiring Changes Required

1. Move DS18B20 data wire from GPIO 4 to GPIO 33
2. Move flow sensor signal wires to new pins (36, 39, 35)
3. Move pressure sensor to GPIO 34
4. Disconnect thermocouple module
5. Connect matrix display ribbon cable to ESP32

## Alternative: ESP32-S3

For a cleaner solution without compromises, consider using an ESP32-S3 which has more GPIO pins available. This would allow keeping all sensors including the thermocouple while adding the matrix display.