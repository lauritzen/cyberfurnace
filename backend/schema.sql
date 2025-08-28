-- Pool Heater Monitoring System Database Schema
-- PostgreSQL

-- Create database (run as superuser)
-- CREATE DATABASE pool_monitoring;

-- Temperature sensors table
CREATE TABLE IF NOT EXISTS temperature_sensors (
    id SERIAL PRIMARY KEY,
    sensor_address VARCHAR(16) UNIQUE NOT NULL,
    sensor_name VARCHAR(100),
    location VARCHAR(100),
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Temperature readings table
CREATE TABLE IF NOT EXISTS temperature_readings (
    id SERIAL PRIMARY KEY,
    sensor_address VARCHAR(16) NOT NULL,
    temperature DECIMAL(5,2) NOT NULL,
    timestamp TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (sensor_address) REFERENCES temperature_sensors(sensor_address)
);

-- Flow sensors table
CREATE TABLE IF NOT EXISTS flow_sensors (
    id SERIAL PRIMARY KEY,
    sensor_type VARCHAR(50) NOT NULL UNIQUE, -- 'pool', 'boiler', 'exchanger'
    sensor_model VARCHAR(50),
    sensor_name VARCHAR(100),
    calibration_factor DECIMAL(5,2),
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Insert default flow sensors
INSERT INTO flow_sensors (sensor_type, sensor_model, sensor_name, calibration_factor) VALUES
    ('pool', 'YF-DN32-S', 'Pool Flow Sensor', 2.5),
    ('boiler', 'YF-G1', 'Boiler Circuit Flow Sensor', 4.5),
    ('exchanger', 'YF-G1', 'Heat Exchanger Flow Sensor', 4.5)
ON CONFLICT (sensor_type) DO NOTHING;

-- Flow readings table
CREATE TABLE IF NOT EXISTS flow_readings (
    id SERIAL PRIMARY KEY,
    sensor_type VARCHAR(50) NOT NULL,
    flow_rate DECIMAL(8,2) NOT NULL, -- L/min
    total_volume DECIMAL(12,2) NOT NULL, -- Total liters
    timestamp TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (sensor_type) REFERENCES flow_sensors(sensor_type)
);

-- Pressure readings table
CREATE TABLE pressure_readings (
    id SERIAL PRIMARY KEY,
    pressure_bar DECIMAL(5,2) NOT NULL,
    voltage DECIMAL(4,2) NOT NULL,
    timestamp TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Chimney temperature readings table  
CREATE TABLE chimney_temperature_readings (
    id SERIAL PRIMARY KEY,
    temperature DECIMAL(5,2) NOT NULL,
    timestamp TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Combined readings view for easier querying
CREATE OR REPLACE VIEW sensor_readings AS
SELECT 
    'temperature' as reading_type,
    ts.sensor_name as sensor_name,
    ts.sensor_address as sensor_id,
    tr.temperature as value,
    '°C' as unit,
    tr.timestamp
FROM temperature_readings tr
JOIN temperature_sensors ts ON tr.sensor_address = ts.sensor_address
UNION ALL
SELECT 
    'flow_rate' as reading_type,
    fs.sensor_name as sensor_name,
    fs.sensor_type as sensor_id,
    fr.flow_rate as value,
    'L/min' as unit,
    fr.timestamp
FROM flow_readings fr
JOIN flow_sensors fs ON fr.sensor_type = fs.sensor_type;

-- Indexes for better query performance
CREATE INDEX idx_temp_readings_timestamp ON temperature_readings(timestamp DESC);
CREATE INDEX idx_temp_readings_sensor_timestamp ON temperature_readings(sensor_address, timestamp DESC);
CREATE INDEX idx_flow_readings_timestamp ON flow_readings(timestamp DESC);
CREATE INDEX idx_flow_readings_sensor_timestamp ON flow_readings(sensor_type, timestamp DESC);

-- Function to automatically update sensor names based on address patterns
CREATE OR REPLACE FUNCTION update_sensor_name()
RETURNS TRIGGER AS $$
BEGIN
    -- Automatically set sensor name if not provided
    IF NEW.sensor_name IS NULL THEN
        NEW.sensor_name := 'Temperature Sensor ' || RIGHT(NEW.sensor_address, 4);
    END IF;
    NEW.updated_at := CURRENT_TIMESTAMP;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER update_sensor_name_trigger
BEFORE INSERT OR UPDATE ON temperature_sensors
FOR EACH ROW
EXECUTE FUNCTION update_sensor_name();

-- Updated latest readings view to include pressure and chimney temp
CREATE OR REPLACE VIEW latest_readings AS
SELECT 
    'Temperature' || ' (' || ts.sensor_name || ')' as metric_name,
    tr.temperature as value,
    '°C' as unit,
    tr.timestamp
FROM temperature_readings tr
JOIN temperature_sensors ts ON tr.sensor_address = ts.sensor_address
WHERE tr.timestamp = (
    SELECT MAX(timestamp) 
    FROM temperature_readings tr2 
    WHERE tr2.sensor_address = tr.sensor_address
)

UNION ALL

SELECT 
    'Flow Rate (' || fs.sensor_name || ')' as metric_name,
    fr.flow_rate as value,
    'L/min' as unit,
    fr.timestamp
FROM flow_readings fr
JOIN flow_sensors fs ON fr.sensor_type = fs.sensor_type
WHERE fr.timestamp = (
    SELECT MAX(timestamp) 
    FROM flow_readings fr2 
    WHERE fr2.sensor_type = fr.sensor_type
)

UNION ALL

SELECT 
    'Boiler Pressure' as metric_name,
    pr.pressure_bar as value,
    'bar' as unit,
    pr.timestamp
FROM pressure_readings pr
WHERE pr.timestamp = (SELECT MAX(timestamp) FROM pressure_readings)

UNION ALL

SELECT 
    'Chimney Temperature' as metric_name,
    ctr.temperature as value,
    '°C' as unit,
    ctr.timestamp
FROM chimney_temperature_readings ctr
WHERE ctr.timestamp = (SELECT MAX(timestamp) FROM chimney_temperature_readings);

-- Create indexes for performance
CREATE INDEX idx_pressure_readings_timestamp ON pressure_readings(timestamp);
CREATE INDEX idx_chimney_temperature_readings_timestamp ON chimney_temperature_readings(timestamp);

-- Maintenance: Function to delete old data (optional)
CREATE OR REPLACE FUNCTION delete_old_readings(days_to_keep INTEGER DEFAULT 365)
RETURNS void AS $$
BEGIN
    DELETE FROM temperature_readings 
    WHERE timestamp < CURRENT_TIMESTAMP - INTERVAL '1 day' * days_to_keep;
    
    DELETE FROM flow_readings 
    WHERE timestamp < CURRENT_TIMESTAMP - INTERVAL '1 day' * days_to_keep;
END;
$$ LANGUAGE plpgsql; 