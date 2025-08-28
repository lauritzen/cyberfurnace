# Pool Heater Circuit Diagram Guide

Based on your pool heater system images, I've created an interactive circuit diagram that shows real-time temperature and flow data. Here's how to use it:

## 🎯 What It Shows

The circuit diagram displays:
- **Pool Circuit** (bottom): Water flow from pool through heat exchanger and back
- **Boiler Circuit** (top): Hot water from boiler through heat exchanger
- **Temperature Sensors**: Pool in/out, Boiler in/out (your 4 DS18B20 sensors)
- **Flow Sensors**: Pool, Boiler, and Heat Exchanger flows (your 3 flow meters)
- **Real-time Calculations**: Temperature deltas and efficiency

## 🌐 Access Options

### Option 1: Standalone Web Page
Access the full interactive version:
```
http://localhost:8000/circuit
```

Features:
- ✅ Full-screen interactive diagram
- ✅ Real-time data updates every 5 seconds
- ✅ Animated flow indicators
- ✅ Click sensors for details
- ✅ System status panel
- ✅ Automatic color coding (hot/cold pipes)

### Option 2: Embed in Grafana Dashboard

#### Step 1: Add HTML Panel
1. Edit your Grafana dashboard
2. Add new panel → Visualization: **HTML**
3. Copy the content from `grafana-circuit-panel.html`
4. Paste into the HTML panel

#### Step 2: Connect Real Data (Advanced)
To use real sensor data in Grafana HTML panel:

1. **Add data queries** to the HTML panel:
   ```sql
   -- Temperature sensors
   SELECT 
     sensor_name,
     temperature 
   FROM latest_readings 
   WHERE metric_name LIKE '%Temperature%'
   
   -- Flow sensors  
   SELECT 
     sensor_name,
     flow_rate 
   FROM latest_readings 
   WHERE metric_name LIKE '%Flow%'
   ```

2. **Modify the JavaScript** in the HTML panel:
   ```javascript
   // Access Grafana data
   const data = this.data;
   
   // Update elements with real data
   data.series.forEach(series => {
     // Map your sensor data to diagram elements
   });
   ```

## 📊 Circuit Diagram Features

### Temperature Sensors (Orange Circles)
- **Pool In**: Temperature entering heat exchanger from pool
- **Pool Out**: Temperature returning to pool (should be higher)
- **Boiler In**: Temperature entering heat exchanger from boiler  
- **Boiler Out**: Temperature returning to boiler (should be lower)

### Flow Sensors (Purple Squares)
- **Pool Flow**: Water flow rate through pool circuit
- **Boiler Flow**: Water flow rate through boiler circuit
- **HX Flow**: Flow rate through heat exchanger

### Visual Indicators
- **Pipe Colors**: 
  - 🔵 Blue = Cold water
  - 🔴 Red = Hot water
- **Animated Dashes**: Show flow direction
- **Temperature Colors**: Auto-adjust based on readings
- **Status Indicators**: Green = OK, Yellow = Warning, Red = Error

### Calculated Metrics
- **Pool ΔT**: Temperature gain in pool circuit
- **Boiler ΔT**: Temperature loss in boiler circuit  
- **Efficiency**: Heat transfer efficiency (Pool ΔT / Boiler ΔT)

## 🛠️ Customization

### Update Sensor Mapping
Edit the JavaScript in `circuit-diagram.html` to match your sensor names:

```javascript
// Map your actual sensor addresses to diagram positions
const sensorMapping = {
  '28ff1234567890ab': 'pool-in',
  '28ff2345678901bc': 'pool-out', 
  '28ff3456789012cd': 'boiler-in',
  '28ff4567890123de': 'boiler-out'
};
```

### Adjust Flow Calibration
Update flow sensor calibration in the ESP32 code if needed:
```cpp
const float FLOW_CALIBRATION_POOL = 2.5;       // YF-DN32-S
const float FLOW_CALIBRATION_BOILER = 4.5;     // YF-G1  
const float FLOW_CALIBRATION_EXCHANGER = 4.5;  // YF-G1
```

### Change Update Intervals
```javascript
const UPDATE_INTERVAL = 5000; // 5 seconds (adjust as needed)
```

## 🔧 Integration with Your System

### Temperature Sensor Placement
Based on your images, place sensors at:
1. **Pool In**: Before heat exchanger (cold side)
2. **Pool Out**: After heat exchanger (warm side)
3. **Boiler In**: Return line to boiler (cooler)
4. **Boiler Out**: Supply from boiler (hottest)

### Flow Sensor Placement  
1. **Pool Flow (YF-DN32-S)**: Main pool circulation line
2. **Boiler Flow (YF-G1)**: Boiler circuit supply
3. **Heat Exchanger Flow (YF-G1)**: Through heat exchanger

## 📈 Expected Values

### Normal Operation
- **Pool In**: 20-25°C
- **Pool Out**: 25-30°C (3-5°C higher than Pool In)
- **Boiler In**: 25-35°C  
- **Boiler Out**: 35-45°C (5-10°C higher than Boiler In)
- **Pool ΔT**: 3-8°C gain
- **Boiler ΔT**: 5-15°C loss
- **Efficiency**: 40-80%

### Flow Rates
- **Pool Circuit**: 10-25 L/min
- **Boiler Circuit**: 8-20 L/min  
- **Heat Exchanger**: 5-15 L/min

## 🚨 Troubleshooting

### No Data Showing
1. Check ESP32 is sending data: `curl http://localhost:8000/api/latest`
2. Verify sensor addresses in database
3. Check browser console for errors

### Incorrect Values
1. Verify sensor calibration
2. Check flow sensor orientation (arrow = flow direction)
3. Ensure pull-up resistor on temperature sensors

### Performance Issues
1. Reduce update frequency if needed
2. Clear old data: See `clear-test-data.sql`
3. Monitor database size

## 🎨 Advanced Features

### Add Alarms
```javascript
// Add to updateDisplay function
if (poolDelta < 2) {
  // Show low efficiency warning
  document.getElementById('pool-status').textContent = 'Low Efficiency';
}
```

### Historical Overlay
```javascript
// Add trend indicators
const trend = calculateTrend(historicalData);
// Show arrows indicating increasing/decreasing temps
```

The circuit diagram provides a clear visual representation of your pool heating system's performance and helps identify issues quickly! 