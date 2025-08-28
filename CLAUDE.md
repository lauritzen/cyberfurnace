# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

This is a pool heater monitoring system with three main components:
1. **ESP32 with sensors** (Arduino/PlatformIO) - Collects temperature, flow, pressure, and chimney temperature data
2. **Backend API** (Node.js/Express) - Receives data and stores in PostgreSQL
3. **Visualization** - Grafana dashboards

## Key Commands

### ESP32 Development
```bash
# Build and upload to ESP32
cd pool_heater_monitor
pio run -t upload

# Monitor serial output
pio device monitor -b 115200
```

### Backend Development
```bash
cd backend

# Install dependencies
npm install

# Run development server with auto-reload
npm run dev

# Start production server
npm start

# Initialize database (first time setup)
psql -U postgres -d pool_monitoring -f schema.sql

# Start all services with Docker
docker-compose up -d
```

### Testing
```bash
# Send test data to backend
cd backend
node test-data-sender.js

# Check database directly
docker-compose exec postgres psql -U postgres -d pool_monitoring -c "SELECT * FROM latest_readings;"
```

## Architecture & Key Files

### Data Flow Architecture
1. **ESP32** (`pool_heater_monitor/pool_heater_monitor.ino`) reads sensors every 10 seconds
2. Data POSTed to backend API every 1 second
3. **Backend API** (`backend/server.js`) stores in PostgreSQL
4. **Grafana** queries database for visualization

### ESP32 Components
- `pool_heater_monitor/pool_heater_monitor.ino` - Main sensor reading and WiFi logic
- Sensors: 4x DS18B20 (temp), 3x flow sensors, 1x pressure, 1x MAX31855 (chimney)
- Web interface at `http://[ESP32-IP]/` for live sensor readings

### Backend Structure
- `backend/server.js` - Express API server, handles all endpoints
- `backend/schema.sql` - PostgreSQL database schema with tables and views
- `backend/docker-compose.yml` - Container orchestration for PostgreSQL, backend, Grafana
- Database views: `latest_readings`, `sensor_readings` for simplified queries

### API Endpoints
- `POST /data` - Receive sensor data from ESP32
- `GET /api/latest` - Current readings
- `GET /api/temperatures/{hours}` - Temperature history
- `GET /api/flow/{hours}` - Flow history
- `GET /api/pressure/{hours}` - Pressure history
- `GET /circuit` - Interactive circuit diagram

## Important Configuration

### WiFi Credentials (ESP32)
Already configured in code - SSID: `FTTH_CR1527`

### Backend URL
Update in ESP32 code: `String backendUrl = "http://192.168.0.174:8000/data";`

### Environment Variables (Backend)
Create `backend/.env`:
```
DB_HOST=localhost
DB_PORT=5432
DB_NAME=pool_monitoring
DB_USER=postgres
DB_PASSWORD=your_password
PORT=8000
```

### Service Ports
- Backend API: 8000
- Grafana: 3001
- PostgreSQL: 5432

## Data Format

### Backend API Format
```json
{
  "temperatures": [
    {"addr": "28ff1234567890ab", "temp": 25.5}
  ],
  "flow": {
    "pool_rate": 15.2,
    "boiler_rate": 12.5,
    "exchanger_rate": 10.8,
    "pool_total": 1520.5,
    "boiler_total": 1250.3,
    "exchanger_total": 1080.7
  },
  "pressure": {
    "voltage": 2.5,
    "bar": 1.5
  },
  "chimney": {
    "temperature": 150.5
  }
}
```

## Database Schema Key Points

Tables:
- `temperature_readings` - Temperature sensor data with sensor_id foreign key
- `flow_readings` - Flow rates and volumes with sensor_id foreign key
- `pressure_readings` - Pressure data
- `chimney_temperature_readings` - Chimney temperature data

Views for easy access:
- `latest_readings` - Most recent value from each sensor
- `sensor_readings` - Combined data from all sensor types

Maintenance function: `delete_old_readings(days)` - Clean up old data