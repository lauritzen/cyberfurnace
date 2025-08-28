# Grafana Dashboard Setup

The Grafana dashboard should now auto-provision when you start the Docker containers.

## Steps to Access Dashboard

1. **Restart Docker Compose** (to pick up the new provisioning files):
   ```bash
   cd backend
   docker-compose down
   docker-compose up -d --build
   ```

2. **Access Grafana**:
   - URL: http://localhost:3001
   - Username: `admin`
   - Password: `admin`

3. **Verify Setup**:
   - The PostgreSQL datasource should be automatically configured
   - The "Pool Heater Monitoring" dashboard should appear in the dashboard list
   - If you don't see the dashboard immediately, wait 10 seconds and refresh

## Generate Test Data

To see the dashboard in action, use the test data sender:

```bash
cd backend
node test-data-sender.js
```

This will send realistic sensor data every 10 seconds.

## Dashboard Panels

The dashboard includes:
- **Current Temperatures** - Real-time temperature readings
- **Temperature History** - Time series graph
- **Current Flow Rates** - Real-time flow rates  
- **Flow Rate History** - Time series graph
- **Total Volume** - Accumulated volume through each sensor
- **Temperature Sensor Details** - Table with sensor metadata

## Troubleshooting

If the dashboard doesn't appear:

1. **Check Grafana logs**:
   ```bash
   docker-compose logs grafana
   ```

2. **Verify data source**:
   - Go to Configuration → Data Sources
   - Should see "PostgreSQL" configured and working

3. **Check for provisioning errors**:
   ```bash
   docker-compose exec grafana ls -la /etc/grafana/provisioning/
   ```

4. **Manually import dashboard** (if auto-provisioning fails):
   - Go to + → Import
   - Upload `grafana/dashboard.json` from the backend directory

## Accessing Real Data

Once your ESP32 is sending data:
1. Update the ESP32 backend URL to your server IP
2. The dashboard will automatically show real sensor readings
3. Historical data will build up over time 