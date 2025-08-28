-- Pool Monitoring Database - Clear Test Data
-- Choose one of the options below based on your needs

-- OPTION 1: Clear ALL data (complete reset)
-- This removes all temperature and flow readings but keeps sensor metadata
TRUNCATE TABLE temperature_readings;
TRUNCATE TABLE flow_readings;

-- OPTION 2: Clear data from today only
-- DELETE FROM temperature_readings WHERE DATE(timestamp) = CURRENT_DATE;
-- DELETE FROM flow_readings WHERE DATE(timestamp) = CURRENT_DATE;

-- OPTION 3: Clear data from last X hours (change 24 to desired hours)
-- DELETE FROM temperature_readings WHERE timestamp > NOW() - INTERVAL '24 hours';
-- DELETE FROM flow_readings WHERE timestamp > NOW() - INTERVAL '24 hours';

-- OPTION 4: Clear data from specific time range
-- DELETE FROM temperature_readings WHERE timestamp BETWEEN '2024-01-01' AND '2024-01-02';
-- DELETE FROM flow_readings WHERE timestamp BETWEEN '2024-01-01' AND '2024-01-02';

-- OPTION 5: Nuclear option - Reset everything including sensor metadata
-- WARNING: This will remove all sensors and require them to be re-registered
-- TRUNCATE TABLE temperature_readings;
-- TRUNCATE TABLE flow_readings;
-- TRUNCATE TABLE temperature_sensors CASCADE;
-- DELETE FROM flow_sensors WHERE sensor_type IN ('pool', 'boiler', 'exchanger');
-- INSERT INTO flow_sensors (sensor_type, sensor_model, sensor_name, calibration_factor) VALUES
--     ('pool', 'YF-DN32-S', 'Pool Flow Sensor', 2.5),
--     ('boiler', 'YF-G1', 'Boiler Circuit Flow Sensor', 4.5),
--     ('exchanger', 'YF-G1', 'Heat Exchanger Flow Sensor', 4.5);

-- Show remaining data after cleanup
SELECT 'Temperature readings remaining:' as info, COUNT(*) as count FROM temperature_readings
UNION ALL
SELECT 'Flow readings remaining:', COUNT(*) FROM flow_readings
UNION ALL  
SELECT 'Temperature sensors:', COUNT(*) FROM temperature_sensors; 