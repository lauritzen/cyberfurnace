#include <Wire.h>
#include <WiFi.h>
#include <WiFiMulti.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <ArduinoJson.h>
#include <esp_task_wdt.h>
#include <SPI.h>
#include "pool-screen.h"

// Debug options - set to false to disable problematic features
#define ENABLE_THERMOCOUPLE false  // Disabled - pins needed for matrix display
#define ENABLE_PRESSURE_SENSOR false
#define ENABLE_FLOW_INTERRUPTS false  // Disabled - GPIO 18 needed for display, using polling instead
#define ENABLE_WIFI true  // Disabled for debugging - set to true once basic system works
#define ENABLE_MATRIX_DISPLAY true  // Enable the 2x 64x64 LED matrix display

#if ENABLE_THERMOCOUPLE
#include "Adafruit_MAX31855.h"
#endif

// WiFi credentials
const char* ssid = "IOLA";
const char* password = "1billion";

// WiFiMulti instance for stable connections
WiFiMulti wifiMulti;

// Backend endpoint (make this configurable)
String backendUrl = "http://192.168.1.2:8000/data"; // Updated to port 8000

// Data wire moved from GPIO 4 to GPIO 33 (GPIO 4 needed for display LAT pin)
#define DEFAULT_ONE_WIRE_BUS 33

// Flow sensor pins (moved to input-only pins, will use polling)
#define FLOW_SENSOR_POOL_PIN 36      // YF-DN32-S - Pool flow (moved from 18, input-only pin)
#define FLOW_SENSOR_BOILER_PIN 39    // YF-G1 - Boiler circuit flow (moved from 19, input-only pin)
#define FLOW_SENSOR_EXCHANGER_PIN 35 // YF-G1 - Heat exchanger flow (moved from 21, input-only pin)

// Pressure sensor pin (analog input)
#define PRESSURE_SENSOR_PIN 34       // Boiler pressure sensor (0.5V-4.5V = 0-100 PSI) - moved from 14

// MAX31855 thermocouple pins (SPI)
#define THERMOCOUPLE_CS_PIN 5        // Chip Select for MAX31855
#define THERMOCOUPLE_DO_PIN 12       // Data Out (MISO) - GPIO 19
#define THERMOCOUPLE_CLK_PIN 13      // Clock (SCK) - GPIO 18

// Flow sensor calibration factors (pulses per liter)
// YF-DN32-S (DN32 = 1.25" pipe): ~2.5 pulses/L (adjust based on your calibration)
// YF-G1 (DN25 = 1" pipe): ~4.5 pulses/L (adjust based on your calibration)
const float FLOW_CALIBRATION_POOL = 2.5;       // Pulses per liter for YF-DN32-S
const float FLOW_CALIBRATION_BOILER = 4.5;     // Pulses per liter for YF-G1
const float FLOW_CALIBRATION_EXCHANGER = 4.5;  // Pulses per liter for YF-G1

// Flow sensor data
volatile unsigned long flowPulseCountPool = 0;
volatile unsigned long flowPulseCountBoiler = 0;
volatile unsigned long flowPulseCountExchanger = 0;
unsigned long lastFlowCalcTime = 0;
float flowRatePool = 0.0;       // L/min
float flowRateBoiler = 0.0;     // L/min
float flowRateExchanger = 0.0;  // L/min
float totalVolumePool = 0.0;    // Total liters
float totalVolumeBoiler = 0.0;  // Total liters
float totalVolumeExchanger = 0.0; // Total liters

// Pressure sensor data
float pressureVoltage = 0.0;    // Raw voltage reading
float pressureBar = 0.0;        // Converted pressure in bar

// Chimney thermocouple data
float chimneyTemperature = 0.0; // Temperature in °C

#if ENABLE_THERMOCOUPLE
// MAX31855 thermocouple amplifier instance
Adafruit_MAX31855 thermocouple(THERMOCOUPLE_CLK_PIN, THERMOCOUPLE_CS_PIN, THERMOCOUPLE_DO_PIN);
#endif

// Array of GPIO pins to scan for sensors
// Using GPIO 33 now since GPIO 4 is used by display
const int GPIO_PINS_TO_SCAN[] = {33};
const int NUM_PINS_TO_SCAN = sizeof(GPIO_PINS_TO_SCAN) / sizeof(GPIO_PINS_TO_SCAN[0]);

// Current GPIO pin being used
int currentOneWirePin = DEFAULT_ONE_WIRE_BUS;

#if ENABLE_MATRIX_DISPLAY
// Variables for display updates
unsigned long lastDisplayUpdate = 0;
const unsigned long DISPLAY_UPDATE_INTERVAL = 1000; // Update display every second
double lastPoolTemp = 0.0;
unsigned long lastDeltaTComputation = 0;
const unsigned long deltaTComputationInterval = 60000; // Compute delta T every minute
double poolDeltaT = 0.0;
#endif

// OneWire and DallasTemperature instances (will be recreated as needed)
OneWire* oneWire = nullptr;
DallasTemperature* sensors = nullptr;

// Web server on port 80
WebServer server(80);

// Structure to hold sensor data
struct SensorData {
  String address;
  float temperature;
  unsigned long timestamp;
  int gpioPin;
};

// Array to store latest sensor readings
SensorData sensorReadings[8]; // Increased to 8 to handle multiple pins
int sensorCount = 0;

// Timing variables
unsigned long lastPostTime = 0;
const unsigned long postInterval = 1000; // Post every 1 second (changed from 60000)
unsigned long lastScanTime = 0;
const unsigned long scanInterval = 300000; // Rescan for sensors every 5 minutes

// Interrupt handlers for flow sensors
void IRAM_ATTR flowPulseCounterPool() {
  flowPulseCountPool++;
}

void IRAM_ATTR flowPulseCounterBoiler() {
  flowPulseCountBoiler++;
}

void IRAM_ATTR flowPulseCounterExchanger() {
  flowPulseCountExchanger++;
}

// Calculate flow rates
// Variables for polling-based flow measurement
bool lastFlowStatePool = false;
bool lastFlowStateBoiler = false;
bool lastFlowStateExchanger = false;

void pollFlowSensors() {
  // Poll flow sensors for state changes (since we can't use interrupts on input-only pins)
  bool currentStatePool = digitalRead(FLOW_SENSOR_POOL_PIN);
  bool currentStateBoiler = digitalRead(FLOW_SENSOR_BOILER_PIN);
  bool currentStateExchanger = digitalRead(FLOW_SENSOR_EXCHANGER_PIN);
  
  // Count falling edges (HIGH to LOW transitions)
  if (lastFlowStatePool && !currentStatePool) {
    flowPulseCountPool++;
  }
  if (lastFlowStateBoiler && !currentStateBoiler) {
    flowPulseCountBoiler++;
  }
  if (lastFlowStateExchanger && !currentStateExchanger) {
    flowPulseCountExchanger++;
  }
  
  lastFlowStatePool = currentStatePool;
  lastFlowStateBoiler = currentStateBoiler;
  lastFlowStateExchanger = currentStateExchanger;
}

void calculateFlowRates() {
  // Poll sensors continuously when not using interrupts
  if (!ENABLE_FLOW_INTERRUPTS) {
    pollFlowSensors();
  }
  
  unsigned long currentTime = millis();
  unsigned long timeDiff = currentTime - lastFlowCalcTime;
  
  if (timeDiff >= 1000) { // Calculate every second
#if ENABLE_FLOW_INTERRUPTS
    // Disable interrupts while reading pulse counts
    noInterrupts();
    unsigned long pulsePool = flowPulseCountPool;
    unsigned long pulseBoiler = flowPulseCountBoiler;
    unsigned long pulseExchanger = flowPulseCountExchanger;
    flowPulseCountPool = 0;
    flowPulseCountBoiler = 0;
    flowPulseCountExchanger = 0;
    interrupts();
#else
    // Using polling - just read and reset counters
    unsigned long pulsePool = flowPulseCountPool;
    unsigned long pulseBoiler = flowPulseCountBoiler;
    unsigned long pulseExchanger = flowPulseCountExchanger;
    flowPulseCountPool = 0;
    flowPulseCountBoiler = 0;
    flowPulseCountExchanger = 0;
#endif
    
    // Calculate flow rates (L/min)
    float timeDiffMinutes = timeDiff / 60000.0;
    
    flowRatePool = (pulsePool / FLOW_CALIBRATION_POOL) / timeDiffMinutes;
    flowRateBoiler = (pulseBoiler / FLOW_CALIBRATION_BOILER) / timeDiffMinutes;
    flowRateExchanger = (pulseExchanger / FLOW_CALIBRATION_EXCHANGER) / timeDiffMinutes;
    
    // Update total volumes
    totalVolumePool += (pulsePool / FLOW_CALIBRATION_POOL);
    totalVolumeBoiler += (pulseBoiler / FLOW_CALIBRATION_BOILER);
    totalVolumeExchanger += (pulseExchanger / FLOW_CALIBRATION_EXCHANGER);
    
    // Debug output
    if (flowRatePool > 0 || flowRateBoiler > 0 || flowRateExchanger > 0) {
      Serial.println("\n--- Flow Rates ---");
      Serial.print("Pool: ");
      Serial.print(flowRatePool);
      Serial.print(" L/min (Total: ");
      Serial.print(totalVolumePool);
      Serial.println(" L)");
      
      Serial.print("Boiler Circuit: ");
      Serial.print(flowRateBoiler);
      Serial.print(" L/min (Total: ");
      Serial.print(totalVolumeBoiler);
      Serial.println(" L)");
      
      Serial.print("Heat Exchanger: ");
      Serial.print(flowRateExchanger);
      Serial.print(" L/min (Total: ");
      Serial.print(totalVolumeExchanger);
      Serial.println(" L)");
    }
    
    lastFlowCalcTime = currentTime;
  }
}

// Read pressure sensor (analog voltage to bar conversion)
void readPressureSensor() {
#if ENABLE_PRESSURE_SENSOR
  // Read analog value (0-4095 for 12-bit ADC)
  int analogValue = analogRead(PRESSURE_SENSOR_PIN);
  
  // Convert to voltage (3.3V reference)
  pressureVoltage = (analogValue / 4095.0) * 3.3;
  
  // Convert voltage to PSI: PSI = (voltage - 0.5) * 25
  // Then convert PSI to bar: bar = PSI * 0.0689476
  float psi = max(0.0, (pressureVoltage - 0.5) * 25.0);
  pressureBar = psi * 0.0689476;
  
  Serial.print("Pressure: ");
  Serial.print(pressureVoltage, 3);
  Serial.print("V (");
  Serial.print(psi, 2);
  Serial.print(" PSI / ");
  Serial.print(pressureBar, 3);
  Serial.println(" bar)");
#else
  // Pressure sensor disabled
  pressureVoltage = 0.0;
  pressureBar = 0.0;
#endif
}

// Read chimney thermocouple temperature
void readChimneyTemperature() {
#if ENABLE_THERMOCOUPLE
  try {
    chimneyTemperature = thermocouple.readCelsius();
    yield(); // Allow other tasks
    
    Serial.print("Chimney temperature: ");
    if (isnan(chimneyTemperature)) {
      Serial.println("Thermocouple fault detected!");
      chimneyTemperature = -999; // Error value
    } else {
      Serial.print(chimneyTemperature);
      Serial.println("°C");
    }
    
    // Check for thermocouple faults with timeout
    yield();
    uint8_t fault = thermocouple.readError();
    if (fault) {
      Serial.print("Thermocouple fault(s): ");
      if (fault & MAX31855_FAULT_OPEN) Serial.print("OPEN ");
      if (fault & MAX31855_FAULT_SHORT_GND) Serial.print("SHORT_GND ");
      if (fault & MAX31855_FAULT_SHORT_VCC) Serial.print("SHORT_VCC ");
      Serial.println();
    }
  } catch (...) {
    Serial.println("ERROR: Exception reading thermocouple!");
    chimneyTemperature = -999; // Error value
  }
#else
  // Thermocouple disabled - set to error value
  chimneyTemperature = -999;
#endif
}

// Convert device address to string
String deviceAddressToString(DeviceAddress deviceAddress) {
  String str = "";
  for (uint8_t i = 0; i < 8; i++) {
    if (deviceAddress[i] < 16) str += "0";
    str += String(deviceAddress[i], HEX);
  }
  return str;
}

// Print device address to serial
void printAddress(DeviceAddress deviceAddress) {
  for (uint8_t i = 0; i < 8; i++) {
    if (deviceAddress[i] < 16) Serial.print("0");
    Serial.print(deviceAddress[i], HEX);
  }
}

// Safe scan function with better error handling
bool isSafePin(int pin) {
  // List of pins that are known to cause issues
  if (pin >= 6 && pin <= 11) return false;  // Flash pins
  if (pin == 0) return false;               // Boot pin
  if (pin == 1 || pin == 3) return false;   // UART pins
  if (pin == 2) return false;               // Often connected to LED
  if (pin == 12) return false;              // Boot fail if pulled high
  if (pin >= 34 && pin <= 39) return false; // Input only pins
  return true;
}

// Scan a specific GPIO pin for sensors
int scanGpioForSensors(int pin) {
  Serial.print("Scanning GPIO ");
  Serial.print(pin);
  Serial.print(" for DS18B20 sensors... ");
  
  // Safety check
  if (!isSafePin(pin)) {
    Serial.println("Skipped (Unsafe pin)");
    return 0;
  }
  
  // Add try-catch style error handling
  int deviceCount = 0;
  
  // Yield to prevent watchdog timeout
  yield();
  delay(10);
  
  // Disable interrupts during critical section
  portDISABLE_INTERRUPTS();
  
  try {
    // Create temporary OneWire and DallasTemperature instances
    OneWire* tempOneWire = new OneWire(pin);
    
    // Re-enable interrupts
    portENABLE_INTERRUPTS();
    
    if (tempOneWire == nullptr) {
      Serial.println("Failed to create OneWire instance");
      return 0;
    }
    
    // Small delay
    delay(50);
    yield();
    
    DallasTemperature* tempSensors = new DallasTemperature(tempOneWire);
    
    if (tempSensors == nullptr) {
      delete tempOneWire;
      Serial.println("Failed to create DallasTemperature instance");
      return 0;
    }
    
    // Initialize the sensors
    tempSensors->begin();
    
    // Longer delay to let sensors initialize properly
    delay(150);
    yield(); // Allow other tasks to run
    
    // Get device count
    deviceCount = tempSensors->getDeviceCount();
    
    Serial.print("Found ");
    Serial.print(deviceCount);
    Serial.println(" device(s)");
    
    // If we found devices, print their addresses
    if (deviceCount > 0 && deviceCount < 10) { // Sanity check
      DeviceAddress tempDeviceAddress;
      for (int i = 0; i < deviceCount && i < 4; i++) { // Limit to 4 devices per pin
        if (tempSensors->getAddress(tempDeviceAddress, i)) {
          Serial.print("  Device ");
          Serial.print(i);
          Serial.print(" Address: ");
          printAddress(tempDeviceAddress);
          
          // Check if it's a valid DS18B20
          Serial.print(" - ");
          switch (tempDeviceAddress[0]) {
            case 0x10:
              Serial.println("DS18S20");
              break;
            case 0x28:
              Serial.println("DS18B20");
              break;
            case 0x22:
              Serial.println("DS1822");
              break;
            default:
              Serial.println("Unknown device");
          }
        }
        yield(); // Prevent watchdog timeout
        delay(10);
      }
    }
    
    // Clean up
    delete tempSensors;
    delete tempOneWire;
    
  } catch (...) {
    portENABLE_INTERRUPTS(); // Make sure interrupts are re-enabled
    Serial.println("Error during scan!");
    deviceCount = 0;
  }
  
  // Extra delay between pin scans to prevent issues
  delay(100);
  yield();
  
  return deviceCount;
}

// Scan all GPIO pins for sensors
void scanAllPinsForSensors() {
  Serial.println("\n=== Starting comprehensive sensor scan ===");
  Serial.println("Scanning multiple GPIO pins for DS18B20 sensors...\n");
  
  int totalSensorsFound = 0;
  int pinsWithSensors = 0;
  
  // Add watchdog feed if available
  #ifdef ESP32
    esp_task_wdt_reset();
  #endif
  
  for (int i = 0; i < NUM_PINS_TO_SCAN; i++) {
    int pin = GPIO_PINS_TO_SCAN[i];
    
    // Extra safety check for problematic pins
    if (pin >= 6 && pin <= 11) {
      Serial.print("Skipping GPIO ");
      Serial.print(pin);
      Serial.println(" (Flash pin - would crash ESP32)");
      continue;
    }
    
    int count = scanGpioForSensors(pin);
    
    if (count > 0) {
      totalSensorsFound += count;
      pinsWithSensors++;
      
      // If this is the first pin with sensors and we haven't set up our main instances yet
      if (oneWire == nullptr && count > 0) {
        currentOneWirePin = pin;
        oneWire = new OneWire(currentOneWirePin);
        sensors = new DallasTemperature(oneWire);
        sensors->begin();
        
        Serial.print("\nUsing GPIO ");
        Serial.print(currentOneWirePin);
        Serial.println(" as primary OneWire bus");
      }
    }
    
    // Feed watchdog between scans
    #ifdef ESP32
      esp_task_wdt_reset();
    #endif
    
    // Yield to other tasks
    yield();
  }
  
  Serial.println("\n=== Scan Summary ===");
  Serial.print("Total sensors found: ");
  Serial.println(totalSensorsFound);
  Serial.print("Pins with sensors: ");
  Serial.println(pinsWithSensors);
  Serial.println("==================\n");
  
  if (totalSensorsFound == 0) {
    Serial.println("WARNING: No DS18B20 sensors found on any GPIO pin!");
    Serial.println("Please check:");
    Serial.println("1. Sensor connections (VDD to 3.3V, GND to GND, DQ to GPIO)");
    Serial.println("2. Pull-up resistor (4.7kΩ between VDD and DQ)");
    Serial.println("3. Sensor power (some sensors need parasitic power mode)");
    Serial.println("4. Cable integrity and length");
  }
}

// Handle root path
void handleRoot() {
  String html = "<html><head><title>Pool Heater Monitor</title>";
  html += "<meta http-equiv='refresh' content='5'/>";
  html += "<style>body{font-family:Arial;margin:20px;}table{border-collapse:collapse;width:100%;max-width:800px;}";
  html += "th,td{border:1px solid #ddd;padding:8px;text-align:left;}th{background-color:#4CAF50;color:white;}</style></head>";
  html += "<body><h1>Pool Heater Temperature Monitor</h1>";
  html += "<p>WiFi Status: " + String(WiFi.status() == WL_CONNECTED ? "Connected" : "Disconnected") + "</p>";
  html += "<p>IP Address: " + WiFi.localIP().toString() + "</p>";
  html += "<p>Backend URL: " + backendUrl + "</p>";
  html += "<p>Last Update: " + String(millis() / 1000) + " seconds since boot</p>";
  html += "<p>Primary OneWire GPIO: " + String(currentOneWirePin) + "</p>";
  
  // Temperature sensors table
  html += "<h2>Temperature Sensors</h2>";
  html += "<table><tr><th>Sensor ID</th><th>GPIO Pin</th><th>Temperature (°C)</th><th>Temperature (°F)</th><th>Age (seconds)</th></tr>";
  
  for (int i = 0; i < sensorCount; i++) {
    float tempF = sensorReadings[i].temperature * 9.0 / 5.0 + 32.0;
    unsigned long age = (millis() - sensorReadings[i].timestamp) / 1000;
    html += "<tr><td>" + sensorReadings[i].address + "</td>";
    html += "<td>" + String(sensorReadings[i].gpioPin) + "</td>";
    html += "<td>" + String(sensorReadings[i].temperature, 2) + "</td>";
    html += "<td>" + String(tempF, 2) + "</td>";
    html += "<td>" + String(age) + "</td></tr>";
  }
  
  html += "</table>";
  
  // Flow sensors table
  html += "<h2>Flow Sensors</h2>";
  html += "<table><tr><th>Sensor</th><th>Flow Rate (L/min)</th><th>Total Volume (L)</th></tr>";
  html += "<tr><td>Pool (YF-DN32-S)</td><td>" + String(flowRatePool, 2) + "</td><td>" + String(totalVolumePool, 2) + "</td></tr>";
  html += "<tr><td>Boiler Circuit (YF-G1)</td><td>" + String(flowRateBoiler, 2) + "</td><td>" + String(totalVolumeBoiler, 2) + "</td></tr>";
  html += "<tr><td>Heat Exchanger (YF-G1)</td><td>" + String(flowRateExchanger, 2) + "</td><td>" + String(totalVolumeExchanger, 2) + "</td></tr>";
  html += "</table>";
  
  // Pressure sensor table
  html += "<h2>Pressure Sensor</h2>";
  html += "<table><tr><th>Parameter</th><th>Value</th></tr>";
  html += "<tr><td>Boiler Pressure</td><td>" + String(pressureBar, 3) + " bar</td></tr>";
  html += "<tr><td>Raw Voltage</td><td>" + String(pressureVoltage, 3) + " V</td></tr>";
  html += "</table>";
  
  // Chimney temperature table
  html += "<h2>Chimney Temperature</h2>";
  html += "<table><tr><th>Parameter</th><th>Value</th></tr>";
  html += "<tr><td>Chimney Temperature</td><td>" + String(chimneyTemperature, 2) + " °C</td></tr>";
  html += "<tr><td>Chimney Temperature (°F)</td><td>" + String(chimneyTemperature * 9.0 / 5.0 + 32.0, 2) + " °F</td></tr>";
  html += "</table>";
  
  html += "<p><a href='/scan'>Force sensor rescan</a> | <a href='/config'>Configuration</a> | <a href='/reset_flow'>Reset flow totals</a></p>";
  html += "<p><small>Page auto-refreshes every 5 seconds</small></p>";
  html += "</body></html>";
  
  server.send(200, "text/html", html);
}

// Handle API endpoint for JSON data
void handleApi() {
  DynamicJsonDocument doc(2048);
  
  // Temperature data array
  JsonArray tempArray = doc.createNestedArray("temperatures");
  for (int i = 0; i < sensorCount; i++) {
    JsonObject obj = tempArray.createNestedObject();
    obj["addr"] = sensorReadings[i].address;
    obj["temp"] = sensorReadings[i].temperature;
  }
  
  // Flow data object
  JsonObject flowData = doc.createNestedObject("flow");
  flowData["pool_rate"] = flowRatePool;
  flowData["boiler_rate"] = flowRateBoiler;
  flowData["exchanger_rate"] = flowRateExchanger;
  flowData["pool_total"] = totalVolumePool;
  flowData["boiler_total"] = totalVolumeBoiler;
  flowData["exchanger_total"] = totalVolumeExchanger;
  
  // Pressure data object
  JsonObject pressureData = doc.createNestedObject("pressure");
  pressureData["voltage"] = pressureVoltage;
  pressureData["bar"] = pressureBar;
  
  // Chimney data object
  JsonObject chimneyData = doc.createNestedObject("chimney");
  chimneyData["temperature"] = chimneyTemperature;
  
  String jsonString;
  serializeJson(doc, jsonString);
  server.send(200, "application/json", jsonString);
}

// Handle configuration endpoint
void handleConfig() {
  if (server.hasArg("url")) {
    backendUrl = server.arg("url");
    server.send(200, "text/plain", "Backend URL updated to: " + backendUrl);
    Serial.println("Backend URL updated to: " + backendUrl);
  } else {
    String html = "<html><body>";
    html += "<h2>Configuration</h2>";
    html += "<form method='GET' action='/config'>";
    html += "Backend URL: <input type='text' name='url' value='" + backendUrl + "' size='50'>";
    html += "<input type='submit' value='Update'>";
    html += "</form>";
    html += "<p><a href='/'>Back to home</a></p>";
    html += "</body></html>";
    server.send(200, "text/html", html);
  }
}

// Handle scan endpoint
void handleScan() {
  server.send(200, "text/html", "<html><body><h2>Rescanning sensors...</h2><p>Check serial monitor for details.</p><p><a href='/'>Back to home</a></p></body></html>");
  scanAllPinsForSensors();
}

// Handle reset flow totals
void handleResetFlow() {
  totalVolumePool = 0.0;
  totalVolumeBoiler = 0.0;
  totalVolumeExchanger = 0.0;
  server.send(200, "text/html", "<html><body><h2>Flow totals reset!</h2><p><a href='/'>Back to home</a></p></body></html>");
  Serial.println("Flow totals reset by user");
}

// Read temperature sensors
void readSensors() {
  if (sensors == nullptr) {
    Serial.println("No sensors initialized!");
    return;
  }
  
  Serial.println("\n--- Reading sensors ---");
  sensors->requestTemperatures();
  
  DeviceAddress tempDeviceAddress;
  int foundSensors = 0;
  
  // Get current device count
  int deviceCount = sensors->getDeviceCount();
  Serial.print("Device count on GPIO ");
  Serial.print(currentOneWirePin);
  Serial.print(": ");
  Serial.println(deviceCount);
  
  for (int i = 0; i < deviceCount && foundSensors < 8; i++) {
    if (sensors->getAddress(tempDeviceAddress, i)) {
      float tempC = sensors->getTempC(tempDeviceAddress);
      
      Serial.print("Sensor ");
      Serial.print(i);
      Serial.print(" (");
      printAddress(tempDeviceAddress);
      Serial.print("): ");
      
      // Print raw reading first
      Serial.print("Raw reading = ");
      Serial.print(tempC);
      Serial.print("°C");
      
      // Now evaluate if it's valid
      if (tempC != DEVICE_DISCONNECTED_C && tempC != 85.0 && tempC > -50 && tempC < 150) {
        sensorReadings[foundSensors].address = deviceAddressToString(tempDeviceAddress);
        sensorReadings[foundSensors].temperature = tempC;
        sensorReadings[foundSensors].timestamp = millis();
        sensorReadings[foundSensors].gpioPin = currentOneWirePin;
        foundSensors++;
        
        Serial.println(" - VALID");
      } else {
        Serial.print(" - INVALID (");
        if (tempC == DEVICE_DISCONNECTED_C) {
          Serial.print("Device disconnected: ");
          Serial.print(DEVICE_DISCONNECTED_C);
          Serial.print("°C");
        } else if (tempC == 85.0) {
          Serial.print("Power-on reset value");
        } else if (tempC <= -50) {
          Serial.print("Too cold");
        } else if (tempC >= 150) {
          Serial.print("Too hot");
        }
        Serial.println(")");
      }
    }
  }
  
  sensorCount = foundSensors;
  
  Serial.print("Valid readings: ");
  Serial.print(sensorCount);
  Serial.println(" out of ");
  Serial.print(deviceCount);
  Serial.println(" total devices");
  
  if (sensorCount == 0 && deviceCount > 0) {
    Serial.println("WARNING: Sensors detected but no valid readings!");
    Serial.println("Possible issues:");
    Serial.println("- Sensors need more time after power-on");
    Serial.println("- Insufficient power supply");
    Serial.println("- Parasitic power mode issues");
    Serial.println("- Try disconnecting and reconnecting sensors");
  }
}

// Post data to backend
void postDataToBackend() {
  if (WiFi.status() != WL_CONNECTED) {
    static unsigned long lastWifiWarning = 0;
    if (millis() - lastWifiWarning > 60000) { // Print warning once per minute
      Serial.println("WiFi not connected - skipping backend post");
      Serial.print("Current WiFi status: ");
      Serial.println(WiFi.status());
      // Try to reconnect
      Serial.println("Attempting WiFiMulti reconnection...");
      wifiMulti.run();
      lastWifiWarning = millis();
    }
    return;
  }
  
  HTTPClient http;
  http.begin(backendUrl);
  http.addHeader("Content-Type", "application/json");
  
  // Create JSON payload with both temperature and flow data
  DynamicJsonDocument doc(2048);
  
  // Keep the original temperature array format for backward compatibility
  JsonArray tempArray = doc.createNestedArray("temperatures");
  for (int i = 0; i < sensorCount; i++) {
    JsonObject obj = tempArray.createNestedObject();
    obj["addr"] = sensorReadings[i].address;
    obj["temp"] = sensorReadings[i].temperature;
  }
  
  // Add flow data
  JsonObject flowData = doc.createNestedObject("flow");
  flowData["pool_rate"] = flowRatePool;
  flowData["boiler_rate"] = flowRateBoiler;
  flowData["exchanger_rate"] = flowRateExchanger;
  flowData["pool_total"] = totalVolumePool;
  flowData["boiler_total"] = totalVolumeBoiler;
  flowData["exchanger_total"] = totalVolumeExchanger;
  
  // Add pressure data
  JsonObject pressureData = doc.createNestedObject("pressure");
  pressureData["voltage"] = pressureVoltage;
  
  // Add chimney data
  JsonObject chimneyData = doc.createNestedObject("chimney");
  chimneyData["temperature"] = chimneyTemperature;
  
  String jsonString;
  serializeJson(doc, jsonString);
  
  Serial.println("Posting to backend: " + jsonString);
  
  int httpResponseCode = http.POST(jsonString);
  
  if (httpResponseCode > 0) {
    String response = http.getString();
    Serial.print("HTTP Response code: ");
    Serial.println(httpResponseCode);
    Serial.println("Response: " + response);
  } else {
    Serial.print("Error on HTTP request: ");
    Serial.println(httpResponseCode);
  }
  
  http.end();
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  
  Serial.println("\n\nPool Heater Monitor Starting...");
  Serial.println("Version: 1.3 - With Pressure & Thermocouple");
  Serial.println("Debug: ESP32S3 detected");
  
  // Remove problematic watchdog calls that cause "task not found" errors
  Serial.println("DEBUG: Watchdog calls disabled to prevent crashes");
  
  Serial.println("DEBUG: Initializing flow sensors...");
  
  // Initialize flow sensor pins
  pinMode(FLOW_SENSOR_POOL_PIN, INPUT_PULLUP);
  pinMode(FLOW_SENSOR_BOILER_PIN, INPUT_PULLUP);
  pinMode(FLOW_SENSOR_EXCHANGER_PIN, INPUT_PULLUP);
  
  Serial.println("DEBUG: Flow pins configured");
  
#if ENABLE_FLOW_INTERRUPTS
  Serial.println("DEBUG: Attaching flow sensor interrupts...");
  
  // Check if pins support interrupts
  if (digitalPinToInterrupt(FLOW_SENSOR_POOL_PIN) == -1) {
    Serial.println("WARNING: GPIO " + String(FLOW_SENSOR_POOL_PIN) + " does not support interrupts!");
  }
  if (digitalPinToInterrupt(FLOW_SENSOR_BOILER_PIN) == -1) {
    Serial.println("WARNING: GPIO " + String(FLOW_SENSOR_BOILER_PIN) + " does not support interrupts!");
  }
  if (digitalPinToInterrupt(FLOW_SENSOR_EXCHANGER_PIN) == -1) {
    Serial.println("WARNING: GPIO " + String(FLOW_SENSOR_EXCHANGER_PIN) + " does not support interrupts!");
  }
  
  // Attach interrupts for flow sensors
  attachInterrupt(digitalPinToInterrupt(FLOW_SENSOR_POOL_PIN), flowPulseCounterPool, FALLING);
  attachInterrupt(digitalPinToInterrupt(FLOW_SENSOR_BOILER_PIN), flowPulseCounterBoiler, FALLING);
  attachInterrupt(digitalPinToInterrupt(FLOW_SENSOR_EXCHANGER_PIN), flowPulseCounterExchanger, FALLING);
  
  Serial.println("DEBUG: Flow interrupts attached successfully");
#else
  Serial.println("DEBUG: Flow sensor interrupts disabled - using polling mode");
#endif
  Serial.println("Flow sensors initialized:");
  Serial.println("- Pool flow on GPIO " + String(FLOW_SENSOR_POOL_PIN));
  Serial.println("- Boiler flow on GPIO " + String(FLOW_SENSOR_BOILER_PIN));
  Serial.println("- Exchanger flow on GPIO " + String(FLOW_SENSOR_EXCHANGER_PIN));
  
#if ENABLE_PRESSURE_SENSOR
  // Initialize pressure sensor pin
  pinMode(PRESSURE_SENSOR_PIN, INPUT);
  Serial.println("Pressure sensor initialized on GPIO " + String(PRESSURE_SENSOR_PIN));
#else
  Serial.println("Pressure sensor disabled in configuration");
#endif
  
#if ENABLE_THERMOCOUPLE
  // Initialize MAX31855 thermocouple
  Serial.println("Initializing MAX31855 thermocouple...");
  
  yield(); // Allow other tasks
  delay(100); // Short delay
  
  // Test thermocouple connection with error handling
  Serial.println("Testing thermocouple connection...");
  bool thermocoupleOK = false;
  
  try {
    float testTemp = thermocouple.readCelsius();
    yield(); // Allow other tasks
    
    if (isnan(testTemp)) {
      Serial.println("WARNING: MAX31855 thermocouple not detected or faulty!");
      chimneyTemperature = -999; // Set error value
    } else {
      Serial.println("MAX31855 thermocouple initialized successfully");
      Serial.print("Initial chimney temperature: ");
      Serial.print(testTemp);
      Serial.println("°C");
      chimneyTemperature = testTemp;
      thermocoupleOK = true;
    }
  } catch (...) {
    Serial.println("ERROR: Exception during thermocouple initialization!");
    chimneyTemperature = -999; // Set error value
  }
  
  if (!thermocoupleOK) {
    Serial.println("Continuing without thermocouple...");
  }
#else
  Serial.println("Thermocouple disabled in configuration");
  chimneyTemperature = -999; // Disabled
#endif
  
#if ENABLE_WIFI
  Serial.println("DEBUG: Starting WiFiMulti connection...");
  
  // Add WiFi networks (you can add multiple networks for redundancy)
  wifiMulti.addAP(ssid, password);
  // Add the second network for redundancy
  wifiMulti.addAP("xx", "xx");
  
  Serial.println("Added WiFi networks:");
  Serial.println("- xx");
  
  Serial.print("Connecting to WiFi networks... ");
  
  // Connect to WiFi using WiFiMulti (much more stable than WiFi.begin)
  int attempts = 0;
  const int maxAttempts = 20;
  
  while (wifiMulti.run() != WL_CONNECTED && attempts < maxAttempts) {
    delay(500);
    Serial.print(".");
    attempts++;
    yield(); // Allow other tasks
    
    // Status update every 5 attempts
    if (attempts % 5 == 0) {
      Serial.print(" (");
      Serial.print(attempts);
      Serial.print("/");
      Serial.print(maxAttempts);
      Serial.print(")");
    }
  }
  
  Serial.println(); // New line after dots
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("WiFi connected successfully with WiFiMulti!");
    Serial.print("Connected to: ");
    Serial.println(WiFi.SSID());
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
    Serial.print("RSSI: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
    Serial.print("MAC: ");
    Serial.println(WiFi.macAddress());
    
    // Print the URL
    Serial.println("\n=================================");
    Serial.print("Web interface available at: http://");
    Serial.println(WiFi.localIP());
    Serial.println("=================================\n");
  } else {
    Serial.println("Failed to connect to WiFi with WiFiMulti!");
    Serial.print("Final WiFi status: ");
    Serial.println(WiFi.status());
    Serial.println("Check your network credentials and signal strength");
    Serial.println("Continuing without WiFi connection...");
    Serial.println("System will work but won't post data to backend");
  }
  
  // Always continue regardless of WiFi status
  Serial.println("DEBUG: WiFiMulti setup completed, continuing with sensor setup...");
#else
  Serial.println("DEBUG: WiFi disabled in configuration - skipping WiFi setup");
  Serial.println("System will run in offline mode");
#endif
  
  Serial.println("DEBUG: About to scan for temperature sensors...");
  
  // Scan all pins for sensors
  scanAllPinsForSensors();
  
  Serial.println("DEBUG: Temperature sensor scan completed");
  
#if ENABLE_MATRIX_DISPLAY
  Serial.println("Initializing matrix display...");
  InitParams displayParams;
  displayParams.Pins = nullptr;  // Use default pin configuration from pool-screen.cpp
  poolScreenInit(&displayParams);
  
  poolScreenClear();
  poolScreenLog("Pool Monitor v1.0\n");
  delay(1000);
  poolScreenLog("Connecting WiFi...\n");
  delay(1000);
  if (WiFi.status() == WL_CONNECTED) {
    poolScreenLog("WiFi connected\n");
  } else {
    poolScreenLog("WiFi failed\n");
  }
  delay(1000);
  poolScreenLog("Sensors ready\n");
  delay(2000);
  
  Serial.println("Matrix display initialized");
#endif
  
#if ENABLE_WIFI
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("DEBUG: Setting up web server routes...");
    
    // Setup web server routes
    server.on("/", handleRoot);
    server.on("/api", handleApi);
    server.on("/config", handleConfig);
    server.on("/scan", handleScan);
    server.on("/reset_flow", handleResetFlow);
    
    Serial.println("DEBUG: Starting HTTP server...");
    
    // Start server
    server.begin();
    Serial.println("HTTP server started");
  } else {
    Serial.println("DEBUG: WiFi not connected - skipping web server setup");
  }
#else
  Serial.println("DEBUG: WiFi disabled - skipping web server setup");
#endif
  
  Serial.println("DEBUG: Reading sensors for the first time...");
  
  // Read sensors for the first time
  if (sensors != nullptr) {
    readSensors();
  }
  
  Serial.println("DEBUG: Initializing flow calculation timer...");
  
  // Initialize flow calculation timer
  lastFlowCalcTime = millis();
  
  Serial.println("DEBUG: Setup completed successfully!");
  Serial.println("=== System Ready ===");
}

#if ENABLE_MATRIX_DISPLAY
// Function to get temperature by sensor purpose/location
// You may need to adjust these mappings based on your actual sensor addresses
double getPoolInletTemp() {
  // Return the first sensor temperature as pool inlet
  if (sensorCount > 0 && sensorReadings[0].temperature != -127.0) {
    return sensorReadings[0].temperature;
  }
  return 25.0; // Default value
}

double getBoilerTemp() {
  // Return the second sensor temperature as boiler
  if (sensorCount > 1 && sensorReadings[1].temperature != -127.0) {
    return sensorReadings[1].temperature;
  }
  return 30.0; // Default value
}

double getHeatExchangerInTemp() {
  // Return the third sensor temperature as heat exchanger inlet
  if (sensorCount > 2 && sensorReadings[2].temperature != -127.0) {
    return sensorReadings[2].temperature;
  }
  return 60.0; // Default value
}

double getHeatExchangerOutTemp() {
  // Return the fourth sensor temperature as heat exchanger outlet
  if (sensorCount > 3 && sensorReadings[3].temperature != -127.0) {
    return sensorReadings[3].temperature;
  }
  return 55.0; // Default value
}

void updateMatrixDisplay() {
  // Get current pool temperature
  double currentPoolTemp = getPoolInletTemp();
  
  // Calculate delta T (temperature change per hour)
  unsigned long currentMillis = millis();
  if (currentMillis >= lastDeltaTComputation + deltaTComputationInterval) {
    double elapsedHours = (currentMillis - lastDeltaTComputation) / 3600000.0; // Convert ms to hours
    if (elapsedHours > 0) {
      poolDeltaT = (currentPoolTemp - lastPoolTemp) / elapsedHours;
    }
    lastDeltaTComputation = currentMillis;
    lastPoolTemp = currentPoolTemp;
  }
  
  // Prepare display parameters
  DrawParams displayParams;
  displayParams.PoolIn = currentPoolTemp;
  displayParams.PoolInDeltaT = poolDeltaT;
  displayParams.Boiler = getBoilerTemp();
  displayParams.HeatExchangerIn = getHeatExchangerInTemp();
  displayParams.HeatExchangerOut = getHeatExchangerOutTemp();
  
  // Update the display
  poolScreenDraw(&displayParams);
}
#endif

void loop() {
#if ENABLE_WIFI
  // Check WiFi connection status and handle reconnection
  static unsigned long lastWiFiCheck = 0;
  if (millis() - lastWiFiCheck > 10000) { // Check every 10 seconds
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("WiFi disconnected, attempting reconnection...");
      wifiMulti.run(); // Attempt to reconnect
    }
    lastWiFiCheck = millis();
  }
  
  // Handle web server (only if WiFi is enabled and connected)
  if (WiFi.status() == WL_CONNECTED) {
    server.handleClient();
  }
#endif
  
  // Calculate flow rates
  calculateFlowRates();
  
  // Read sensors every 10 seconds
  static unsigned long lastSensorRead = 0;
  if (millis() - lastSensorRead > 10000) {
    readSensors();
    readPressureSensor();
    readChimneyTemperature();
    lastSensorRead = millis();
  }
  
#if ENABLE_WIFI
  // Post to backend at specified interval
  if (millis() - lastPostTime > postInterval) {
    postDataToBackend();
    lastPostTime = millis();
  }
#endif
  
  // Periodic rescan for sensors
  if (millis() - lastScanTime > scanInterval) {
    Serial.println("\nPerforming periodic sensor rescan...");
    scanAllPinsForSensors();
    lastScanTime = millis();
  }
  
#if ENABLE_MATRIX_DISPLAY
  // Update matrix display
  if (millis() - lastDisplayUpdate > DISPLAY_UPDATE_INTERVAL) {
    updateMatrixDisplay();
    lastDisplayUpdate = millis();
  }
#endif
} 