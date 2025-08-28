# Pool Heater Monitoring System - Complete Overview

## System Architecture

The pool heater monitoring system consists of:

1. **ESP32 with Sensors** (Arduino)
   - 4x DS18B20 temperature sensors
   - 3x Hall effect flow sensors (YF-DN32-S and YF-G1)
   - 1x Pressure sensor (0.5-4.5V analog, 0-100 PSI)
   - 1x MAX31855 Thermocouple (chimney temperature)
   - WiFi connectivity

2. **Backend API** (Node.js)
   - Express.js REST API
   - PostgreSQL database
   - Data ingestion and storage

3. **Visualization Options**
   - **Grafana** - Time series dashboards
   - **Web Interface** - Built-in circuit diagram

## Quick Start Guide

### 1. ESP32 Setup

```bash
cd pool_heater_monitor
pio run -t upload  # Uploads pool_heater_monitor.ino
```

### 2. Backend Setup (Docker)

```bash
cd backend
docker-compose up -d
```

This starts:
- PostgreSQL database (port 5432)
- Node.js API (port 8000)
- Grafana (port 3001)

### 3. Access Services

- **API Endpoint**: http://localhost:8000/data
- **Grafana Dashboard**: http://localhost:3001 (admin/admin)
- **Circuit Diagram**: http://localhost:8000/circuit
- **ESP32 Web Interface**: http://[ESP32-IP]/
- **API Health Check**: http://localhost:8000/health

## Data Flow

### Standard Flow
1. ESP32 reads sensors every 10 seconds
2. Data is POSTed to backend every 1 second
3. Backend stores in PostgreSQL
4. Grafana queries database every 30 seconds


## JSON Data Format

### Backend API Format
```json
{
  "temperatures": [
    {"addr": "28ff1234567890ab", "temp": 25.5},
    {"addr": "28ff2345678901bc", "temp": 26.0}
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
    "bar": 1.5  // Auto-calculated from voltage
  },
  "chimney": {
    "temperature": 150.5
  }
}
```

## Database Schema

### Tables
- `temperature_sensors` - Sensor metadata
- `temperature_readings` - Temperature data
- `flow_sensors` - Flow sensor metadata
- `flow_readings` - Flow rate and volume data
- `pressure_readings` - Pressure sensor data
- `chimney_temperature_readings` - Chimney temperature data

### Views
- `latest_readings` - Current values (includes all sensor types)
- `sensor_readings` - Combined data view

## API Endpoints

- `POST /data` - Receive sensor data
- `GET /api/latest` - Latest readings
- `GET /api/temperatures/{hours}` - Temperature history
- `GET /api/flow/{hours}` - Flow history
- `GET /api/pressure/{hours}` - Pressure history
- `GET /api/chimney/{hours}` - Chimney temperature history
- `GET /api/sensors` - List all sensors
- `PUT /api/sensors/temperature/{addr}` - Update sensor info

## Monitoring Features

### Grafana Dashboard Panels
1. **Current Temperatures** - Real-time temperature display
2. **Temperature History** - Time series graph
3. **Current Flow Rates** - Real-time flow rates
4. **Flow History** - Time series graph
5. **Total Volume** - Accumulated water volume
6. **Boiler Pressure** - Current and historical pressure
7. **Chimney Temperature** - Safety monitoring
8. **Circuit Diagram** - Visual system representation

## Troubleshooting

### ESP32 Issues
- Check serial monitor at 115200 baud
- Verify WiFi credentials
- Ensure pull-up resistor on DS18B20 data line
- Check flow sensor 5V power

### No Data in Grafana
- Verify data source configuration
- Check time range selection
- Query database directly:
  ```sql
  docker-compose exec postgres psql -U postgres -d pool_monitoring -c "SELECT * FROM latest_readings;"
  ```

## Maintenance

### Backup Database
```bash
# PostgreSQL
docker-compose exec postgres pg_dump -U postgres pool_monitoring > backup.sql

```

### Clean Old Data
```sql
-- PostgreSQL
SELECT delete_old_readings(365); -- Keep 1 year

```

### Update Sensor Names
```bash
# Via API
curl -X PUT http://localhost:8000/api/sensors/temperature/28ff1234567890ab \
  -H "Content-Type: application/json" \
  -d '{"name": "Pool Inlet", "location": "Equipment Room"}'

```

## Security Considerations

1. Change default passwords in production
2. Use HTTPS for external access
3. Implement API authentication
4. Restrict database access
5. Use environment variables for secrets

## Performance Optimization

- With 1-second data intervals: ~350,000 DB inserts/day
- Consider data aggregation for long-term storage
- Enable PostgreSQL table partitioning for large datasets

## Next Steps

1. ~~Add pressure and chimney temperature sensors~~ ✓
2. Implement automated pool heating control
4. Add water quality sensors (pH, ORP, chlorine)
5. Create mobile app with push notifications
6. Implement energy usage tracking
7. Add weather integration for predictive heating
8. Set up automated backups and monitoring 