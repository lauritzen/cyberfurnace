# Performance Considerations for High-Frequency Data

With the system now configured to send data every second, here are some performance considerations:

## Database Performance

### Expected Load
- **86,400 inserts per sensor per day**
- **~350,000 total inserts per day** (4 temp + 3 flow sensors)
- **~4 inserts per second** during normal operation

### Optimization Tips

1. **Database Indexes** (already implemented in schema.sql):
   ```sql
   -- Existing indexes for performance
   CREATE INDEX idx_temp_readings_timestamp ON temperature_readings(timestamp DESC);
   CREATE INDEX idx_flow_readings_timestamp ON flow_readings(timestamp DESC);
   ```

2. **Connection Pooling** (already configured in server.js):
   ```javascript
   // PostgreSQL connection pool handles concurrent requests
   const pool = new Pool({ /* ... */ });
   ```

## Data Retention

### Automatic Cleanup (Optional)
Add to your maintenance routine:

```sql
-- Run weekly to keep last 30 days of data
SELECT delete_old_readings(30);
```

### Data Aggregation (Optional)
For long-term analysis, consider aggregating old data:

```sql
-- Example: Create hourly averages table
CREATE TABLE hourly_temperature_averages AS
SELECT 
    sensor_address,
    DATE_TRUNC('hour', timestamp) as hour,
    AVG(temperature) as avg_temp,
    MIN(temperature) as min_temp,
    MAX(temperature) as max_temp,
    COUNT(*) as reading_count
FROM temperature_readings 
WHERE timestamp < NOW() - INTERVAL '7 days'
GROUP BY sensor_address, DATE_TRUNC('hour', timestamp);
```

## Alternative Posting Strategies

If you experience performance issues, consider these alternatives:

### 1. Batching (modify ESP32 code)
```cpp
// Collect multiple readings and send in batches
const unsigned long postInterval = 10000; // 10 seconds
// Send 10 readings at once
```

### 2. Smart Posting (only when values change significantly)
```cpp
// Only post if temperature changed by more than 0.1°C
if (abs(currentTemp - lastPostedTemp) > 0.1) {
    postDataToBackend();
}
```

### 3. Adaptive Frequency
```cpp
// High frequency when values are changing, low when stable
unsigned long dynamicInterval = detectingChanges ? 1000 : 10000;
```

## Monitoring Performance

### Database Size
```bash
# Check database size
docker-compose exec postgres psql -U postgres -d pool_monitoring -c "
SELECT pg_size_pretty(pg_database_size('pool_monitoring')) as database_size;
"
```

### API Response Times
```bash
# Test API response time
time curl -X POST http://localhost:8000/data \
  -H "Content-Type: application/json" \
  -d '{"temperatures":[{"addr":"test","temp":25}]}'
```

### Grafana Performance
- Dashboard may need query optimization for large datasets
- Consider using Grafana's data source query caching
- Limit time ranges for heavy queries

## Current Status
The system is optimized for the current 1-second frequency and should handle the load well for typical pool monitoring scenarios. Monitor the database size and consider implementing retention policies based on your storage requirements. 