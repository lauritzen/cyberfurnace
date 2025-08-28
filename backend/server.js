require('dotenv').config();

const express = require('express');
const { Pool } = require('pg');
const cors = require('cors');
const path = require('path');

const app = express();
const port = process.env.PORT || 8000;

// Middleware
app.use(express.json());
app.use(cors());

// Serve static files for circuit diagram
app.use('/static', express.static(path.join(__dirname, '.')));

// PostgreSQL connection
const pool = new Pool({
  user: process.env.DB_USER || 'postgres',
  host: process.env.DB_HOST || 'localhost',
  database: process.env.DB_NAME || 'pool_monitoring',
  password: process.env.DB_PASSWORD || 'password',
  port: process.env.DB_PORT || 5432,
});

// Test database connection
pool.query('SELECT NOW()', (err, res) => {
  if (err) {
    console.error('Database connection error:', err);
  } else {
    console.log('Database connected:', res.rows[0].now);
  }
});

// Main data endpoint
app.post('/data', async (req, res) => {
  const client = await pool.connect();
  
  try {
    await client.query('BEGIN');
    
    const { temperatures, flow, pressure, chimney } = req.body;
    
    // Process temperature readings
    if (temperatures && Array.isArray(temperatures)) {
      for (const temp of temperatures) {
        // Insert sensor if it doesn't exist
        await client.query(
          `INSERT INTO temperature_sensors (sensor_address) 
           VALUES ($1) 
           ON CONFLICT (sensor_address) DO NOTHING`,
          [temp.addr]
        );
        
        // Insert temperature reading
        await client.query(
          `INSERT INTO temperature_readings (sensor_address, temperature) 
           VALUES ($1, $2)`,
          [temp.addr, temp.temp]
        );
      }
    }
    
    // Process flow readings
    if (flow) {
      const flowMappings = [
        { type: 'pool', rate: flow.pool_rate, total: flow.pool_total },
        { type: 'boiler', rate: flow.boiler_rate, total: flow.boiler_total },
        { type: 'exchanger', rate: flow.exchanger_rate, total: flow.exchanger_total }
      ];
      
      for (const flowData of flowMappings) {
        if (flowData.rate !== undefined && flowData.total !== undefined) {
          await client.query(
            `INSERT INTO flow_readings (sensor_type, flow_rate, total_volume) 
             VALUES ($1, $2, $3)`,
            [flowData.type, flowData.rate, flowData.total]
          );
        }
      }
    }
    
    // Process pressure readings (convert voltage to bar)
    if (pressure && pressure.voltage !== undefined) {
      // Convert voltage to PSI: PSI = (voltage - 0.5) * 25
      // Convert PSI to bar: bar = PSI * 0.0689476
      const voltage = parseFloat(pressure.voltage);
      const psi = Math.max(0, (voltage - 0.5) * 25);  // Ensure non-negative
      const bar = psi * 0.0689476;
      
      await client.query(
        `INSERT INTO pressure_readings (pressure_bar, voltage) 
         VALUES ($1, $2)`,
        [bar, voltage]
      );
    }
    
    // Process chimney temperature readings
    if (chimney && chimney.temperature !== undefined) {
      await client.query(
        `INSERT INTO chimney_temperature_readings (temperature) 
         VALUES ($1)`,
        [parseFloat(chimney.temperature)]
      );
    }
    
    await client.query('COMMIT');
    
    console.log(`Data received: ${temperatures?.length || 0} temps, flow data: ${flow ? 'yes' : 'no'}`);
    res.json({ success: true, message: 'Data stored successfully' });
    
  } catch (error) {
    await client.query('ROLLBACK');
    console.error('Error storing data:', error);
    res.status(500).json({ success: false, error: error.message });
  } finally {
    client.release();
  }
});

// Get latest readings
app.get('/api/latest', async (req, res) => {
  try {
    const result = await pool.query('SELECT * FROM latest_readings ORDER BY metric_name');
    res.json(result.rows);
  } catch (error) {
    console.error('Error fetching latest readings:', error);
    res.status(500).json({ error: error.message });
  }
});

// Get temperature history
app.get('/api/temperatures/:hours?', async (req, res) => {
  const hours = req.params.hours || 24;
  
  try {
    const result = await pool.query(
      `SELECT ts.sensor_name, ts.sensor_address, tr.temperature, tr.timestamp
       FROM temperature_readings tr
       JOIN temperature_sensors ts ON tr.sensor_address = ts.sensor_address
       WHERE tr.timestamp > NOW() - INTERVAL '$1 hours'
       ORDER BY tr.timestamp DESC`,
      [hours]
    );
    res.json(result.rows);
  } catch (error) {
    console.error('Error fetching temperature history:', error);
    res.status(500).json({ error: error.message });
  }
});

// Get flow history
app.get('/api/flow/:hours?', async (req, res) => {
  const hours = req.params.hours || 24;
  
  try {
    const result = await pool.query(
      `SELECT fs.sensor_name, fs.sensor_type, fr.flow_rate, fr.total_volume, fr.timestamp
       FROM flow_readings fr
       JOIN flow_sensors fs ON fr.sensor_type = fs.sensor_type
       WHERE fr.timestamp > NOW() - INTERVAL '$1 hours'
       ORDER BY fr.timestamp DESC`,
      [hours]
    );
    res.json(result.rows);
  } catch (error) {
    console.error('Error fetching flow history:', error);
    res.status(500).json({ error: error.message });
  }
});

// Update sensor names
app.put('/api/sensors/temperature/:address', async (req, res) => {
  const { address } = req.params;
  const { name, location } = req.body;
  
  try {
    const result = await pool.query(
      `UPDATE temperature_sensors 
       SET sensor_name = $1, location = $2, updated_at = NOW()
       WHERE sensor_address = $3
       RETURNING *`,
      [name, location, address]
    );
    
    if (result.rows.length === 0) {
      return res.status(404).json({ error: 'Sensor not found' });
    }
    
    res.json(result.rows[0]);
  } catch (error) {
    console.error('Error updating sensor:', error);
    res.status(500).json({ error: error.message });
  }
});

// Get pressure history
app.get('/api/pressure/:hours?', async (req, res) => {
  const hours = req.params.hours || 24;
  
  try {
    const result = await pool.query(
      `SELECT pressure_bar, voltage, timestamp
       FROM pressure_readings
       WHERE timestamp > NOW() - INTERVAL '$1 hours'
       ORDER BY timestamp DESC`,
      [hours]
    );
    res.json(result.rows);
  } catch (error) {
    console.error('Error fetching pressure history:', error);
    res.status(500).json({ error: error.message });
  }
});

// Get chimney temperature history
app.get('/api/chimney/:hours?', async (req, res) => {
  const hours = req.params.hours || 24;
  
  try {
    const result = await pool.query(
      `SELECT temperature, timestamp
       FROM chimney_temperature_readings
       WHERE timestamp > NOW() - INTERVAL '$1 hours'
       ORDER BY timestamp DESC`,
      [hours]
    );
    res.json(result.rows);
  } catch (error) {
    console.error('Error fetching chimney temperature history:', error);
    res.status(500).json({ error: error.message });
  }
});

// Get sensor list
app.get('/api/sensors', async (req, res) => {
  try {
    const tempSensors = await pool.query(
      'SELECT * FROM temperature_sensors ORDER BY sensor_name'
    );
    const flowSensors = await pool.query(
      'SELECT * FROM flow_sensors ORDER BY sensor_name'
    );
    
    res.json({
      temperature: tempSensors.rows,
      flow: flowSensors.rows
    });
  } catch (error) {
    console.error('Error fetching sensors:', error);
    res.status(500).json({ error: error.message });
  }
});

// Serve circuit diagram
app.get('/circuit', (req, res) => {
  res.sendFile(path.join(__dirname, 'circuit-diagram.html'));
});

// Health check
app.get('/health', (req, res) => {
  res.json({ status: 'healthy', timestamp: new Date() });
});

// Start server
app.listen(port, () => {
  console.log(`Pool monitoring server running on port ${port}`);
  console.log(`Receiving data at: http://localhost:${port}/data`);
}); 