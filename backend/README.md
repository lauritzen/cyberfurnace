# Pool Monitoring Backend

This is the backend API server for the pool heater monitoring system. It receives data from ESP32 sensors and stores it in PostgreSQL.

## Features

- RESTful API endpoint to receive sensor data
- PostgreSQL database for data persistence
- Ready-to-import Grafana dashboard
- API endpoints for querying historical data

## Prerequisites

- Node.js 14+ 
- PostgreSQL 12+
- Grafana 8+ (for visualization)

## Installation

1. **Install dependencies:**
   ```bash
   npm install
   ```

2. **Create PostgreSQL database:**
   ```bash
   sudo -u postgres psql
   CREATE DATABASE pool_monitoring;
   \q
   ```

3. **Initialize database schema:**
   ```bash
   psql -U postgres -d pool_monitoring -f schema.sql
   ```

4. **Configure environment variables:**
   Create a `.env` file:
   ```
   DB_HOST=localhost
   DB_PORT=5432
   DB_NAME=pool_monitoring
   DB_USER=postgres
   DB_PASSWORD=your_password_here
   PORT=8000
   ```

5. **Start the server:**
   ```bash
   npm start
   # or for development with auto-reload
   npm run dev
   ```

## API Endpoints

### Receive Sensor Data
- **POST** `/data`
- Receives data from ESP32 in format:
  ```json
  {
    "temperatures": [
      {"addr": "sensor_address", "temp": 25.5}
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

### Query Endpoints
- **GET** `/api/latest` - Get latest readings from all sensors
- **GET** `/api/temperatures/{hours}` - Get temperature history (default 24h)
- **GET** `/api/flow/{hours}` - Get flow history (default 24h)
- **GET** `/api/sensors` - List all sensors
- **PUT** `/api/sensors/temperature/{address}` - Update sensor name/location

### Health Check
- **GET** `/health` - Server health status

## Grafana Setup

1. **Add PostgreSQL data source in Grafana:**
   - Go to Configuration → Data Sources
   - Add PostgreSQL
   - Configure connection:
     - Host: localhost:5432
     - Database: pool_monitoring
     - User: postgres
     - Password: your_password
     - SSL Mode: disable

2. **Import the dashboard:**
   - Go to Dashboards → Import
   - Upload `grafana-dashboard.json`
   - Select your PostgreSQL data source
   - Click Import

## Database Schema

The system uses the following tables:
- `temperature_sensors` - Temperature sensor metadata
- `temperature_readings` - Temperature measurements
- `flow_sensors` - Flow sensor metadata  
- `flow_readings` - Flow rate and volume measurements

Views for easier querying:
- `sensor_readings` - Combined view of all readings
- `latest_readings` - Most recent reading from each sensor

## Maintenance

### Delete old data (keep last 365 days):
```sql
SELECT delete_old_readings(365);
```

### Update sensor names:
```bash
curl -X PUT http://localhost:8000/api/sensors/temperature/28ff1234567890ab \
  -H "Content-Type: application/json" \
  -d '{"name": "Pool Inlet Temp", "location": "Pool Equipment Room"}'
```

## Troubleshooting

### Database connection errors
- Check PostgreSQL is running: `sudo systemctl status postgresql`
- Verify credentials in `.env` file
- Check database exists: `psql -U postgres -l`

### No data showing in Grafana
- Verify data is being received: `tail -f` server logs
- Check time range in Grafana (top right)
- Test database query: 
  ```sql
  SELECT * FROM latest_readings;
  ```

### ESP32 can't connect
- Check firewall allows port 8000
- Verify ESP32 and server are on same network
- Test with curl:
  ```bash
  curl -X POST http://your-server-ip:8000/data \
    -H "Content-Type: application/json" \
    -d '{"temperatures":[{"addr":"test","temp":25}]}'
  ```

## License

MIT 