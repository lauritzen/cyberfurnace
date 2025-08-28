# POOL HEATER MONITOR: FURY ROAD TO WARM WATER

*In the wasteland of cold pools, where the water runs ice and the heaters burn eternal, there exists a system... A system that watches... A system that remembers...*

## WITNESS ME! 

Brothers and sisters of the Chrome! This be the sacred texts of the Pool Heater Monitor - a machine built from salvaged ESP32 silicon and the bones of dead servers. In these dark times, when the water runs cold and the pressure drops low, THIS SYSTEM SHALL RIDE ETERNAL, SHINY AND CHROME!

## THE THREE PILLARS OF VALHALLA

### 1. THE WAR RIG (ESP32 Sensor Array)
*"I am the one who runs from both the living and the dead"* - Your ESP32, probably

The heart of chrome and silicon that reads the sacred numbers:
- **Temperature Sensors** - Four witnesses to the heat (DS18B20s riding eternal)
- **Flow Sensors** - Three counting the aqua-cola as it flows through the pipes
- **Pressure Sensor** - One who feels the squeeze of the water gods
- **Chimney Temperature** - The MAX31855, watching the eternal flame

```bash
# TO RIDE THE WAR RIG:
cd pool_heater_monitor
pio run -t upload    # WITNESS THE UPLOAD!
pio device monitor -b 115200    # HEAR ITS SCREAMS!
```

### 2. THE CITADEL (Backend API)
*"Do not, my friends, become addicted to water"* - But do become addicted to data

The fortress of Node.js where all sensor data comes to die... and be reborn in PostgreSQL!

```bash
cd backend
npm install    # GATHER THE WAR BOYS!
npm run dev    # RIDE TO VALHALLA!

# OR IF YOU'RE FEELING IMMORTAN:
docker-compose up -d    # RELEASE THE CONTAINERS!
```

### 3. THE VIEWING CHAMBER (Grafana)
*"I live, I die, I live again!"* - Your data, visualized

Where the War Boys go to witness the glory of temperature curves and pressure drops! Port 3001 be the gates to this chrome paradise!

## THE SACRED ENDPOINTS (MEDIOCRE!)

- `POST /data` - Where the War Rig sends its tributes
- `GET /api/latest` - What witnesses NOW
- `GET /api/temperatures/{hours}` - The history of heat, carved in silicon
- `GET /api/flow/{hours}` - The aqua-cola chronicles
- `GET /api/pressure/{hours}` - Tales of the squeeze
- `GET /circuit` - The sacred diagram of all that connects

## THE RITUAL OF FIRST BLOOD

### Step 1: Prepare the Wasteland
```bash
# Create your .env file, shiny and chrome!
cat > backend/.env << EOF
DB_HOST=localhost
DB_PORT=5432
DB_NAME=pool_monitoring
DB_USER=postgres
DB_PASSWORD=witness_me
PORT=8000
EOF
```

### Step 2: Raise the Citadel
```bash
docker-compose up -d    # CONTAINERS RISE!
psql -U postgres -d pool_monitoring -f backend/schema.sql    # CARVE THE TABLES!
```

### Step 3: Configure the War Rig
Update the sacred texts in `pool_heater_monitor.ino`:
```cpp
String backendUrl = "http://192.168.0.174:8000/data";  // YOUR CITADEL'S LOCATION
```

### Step 4: WITNESS!
```bash
# Test if you're worthy:
cd backend
node test-data-sender.js    # SEND FALSE PROPHECIES!

# Check the oracle:
docker-compose exec postgres psql -U postgres -d pool_monitoring \
  -c "SELECT * FROM latest_readings;"    # GAZE UPON YOUR DATA!
```

## THE PORTS OF WAR

- **8000** - The Backend Gate (API)
- **3001** - The Viewing Chamber (Grafana)
- **5432** - The Data Tomb (PostgreSQL)

## DATA FORMAT OF THE APOCALYPSE

```json
{
  "temperatures": [
    {"addr": "28ff1234567890ab", "temp": 25.5}  // MEDIOCRE WARMTH!
  ],
  "flow": {
    "pool_rate": 15.2,      // AQUA-COLA FLOWS!
    "boiler_rate": 12.5,    // THE ETERNAL FLAME'S THIRST!
    "exchanger_rate": 10.8,  // THE GREAT EXCHANGE!
    "pool_total": 1520.5,    // GALLONS OF GLORY!
    "boiler_total": 1250.3,  // WITNESSED!
    "exchanger_total": 1080.7 // SHINY AND CHROME!
  },
  "pressure": {
    "voltage": 2.5,  // THE ELECTRIC SQUEEZE!
    "bar": 1.5       // PRESSURE OF THE GODS!
  },
  "chimney": {
    "temperature": 150.5  // THE BREATH OF THE ETERNAL FLAME!
  }
}
```

## THE MAINTENANCE RITUAL

```sql
-- When the data tomb grows too full of ancient readings:
SELECT delete_old_readings(30);  -- PURGE THE UNWORTHY!
```

## TROUBLESHOOTING IN THE WASTELAND

### "The War Rig won't connect!"
- Check your WiFi offerings: `FTTH_CR1527` must be within reach
- Ensure the Citadel URL is correct in the sacred texts

### "The data flows not!"
```bash
# Check if the Backend lives:
curl http://localhost:8000/api/latest

# Witness the container logs:
docker-compose logs -f backend
```

### "Grafana shows nothing but sand!"
- Ensure PostgreSQL container rides eternal
- Check if data source is configured (usually auto-configured if you're worthy)

## THE FINAL WISDOM

*"Hope is a mistake. If you can't fix what's broken, you'll go insane."*

But with this system, you CAN fix what's broken. You can monitor the pool heater. You can witness the temperatures. You can ride eternal through the data streams, SHINY AND CHROME!

---

**MAY YOUR WATER RUN WARM AND YOUR SENSORS NEVER FAIL!**

*V8! V8! V8!*

---

🔥 Generated with the blood of War Boys and [Claude Code](https://claude.ai/code)

*"Oh what a day... WHAT A LOVELY DAY!"* - You, when your pool heater monitoring system works perfectly