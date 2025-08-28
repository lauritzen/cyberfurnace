const http = require('http');

// Configuration
const API_HOST = process.argv[2] || 'localhost';
const API_PORT = process.argv[3] || 3000;
const INTERVAL = 1000; // 1 second to match ESP32 posting frequency

// Generate random temperature between min and max
function randomTemp(min = 20, max = 30) {
  return Math.round((Math.random() * (max - min) + min) * 100) / 100;
}

// Generate random flow rate
function randomFlow(min = 5, max = 20) {
  return Math.round((Math.random() * (max - min) + min) * 100) / 100;
}

// Simulated sensor addresses
const tempSensors = [
  '28ff1234567890ab',
  '28ff2345678901bc',
  '28ff3456789012cd',
  '28ff4567890123de'
];

// Total volumes (accumulating)
let totalVolumes = {
  pool: 0,
  boiler: 0,
  exchanger: 0
};

// Send data to backend
function sendData() {
  // Generate temperature data
  const temperatures = tempSensors.map(addr => ({
    addr: addr,
    temp: randomTemp()
  }));

  // Generate flow data
  const flowRates = {
    pool: randomFlow(10, 20),
    boiler: randomFlow(8, 15),
    exchanger: randomFlow(5, 12)
  };

  // Update total volumes (flow_rate * time_interval_in_minutes)
  totalVolumes.pool += flowRates.pool * (INTERVAL / 60000);
  totalVolumes.boiler += flowRates.boiler * (INTERVAL / 60000);
  totalVolumes.exchanger += flowRates.exchanger * (INTERVAL / 60000);

  // Prepare data payload
  const data = JSON.stringify({
    temperatures: temperatures,
    flow: {
      pool_rate: flowRates.pool,
      boiler_rate: flowRates.boiler,
      exchanger_rate: flowRates.exchanger,
      pool_total: Math.round(totalVolumes.pool * 100) / 100,
      boiler_total: Math.round(totalVolumes.boiler * 100) / 100,
      exchanger_total: Math.round(totalVolumes.exchanger * 100) / 100
    }
  });

  // HTTP request options
  const options = {
    hostname: API_HOST,
    port: API_PORT,
    path: '/data',
    method: 'POST',
    headers: {
      'Content-Type': 'application/json',
      'Content-Length': data.length
    }
  };

  // Send request
  const req = http.request(options, (res) => {
    console.log(`[${new Date().toISOString()}] Status: ${res.statusCode}`);
    console.log('Sent data:', JSON.parse(data));
    
    res.on('data', (d) => {
      console.log('Response:', d.toString());
    });
  });

  req.on('error', (error) => {
    console.error('Error:', error);
  });

  req.write(data);
  req.end();
}

// Start sending data
console.log(`Starting test data sender...`);
console.log(`Sending to: http://${API_HOST}:${API_PORT}/data`);
console.log(`Interval: ${INTERVAL}ms`);
console.log(`Press Ctrl+C to stop\n`);

// Send first data immediately
sendData();

// Then send every interval
setInterval(sendData, INTERVAL);

// Handle graceful shutdown
process.on('SIGINT', () => {
  console.log('\nStopping test data sender...');
  process.exit(0);
}); 