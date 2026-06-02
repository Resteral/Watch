const express = require('express');
const sqlite3 = require('sqlite3').verbose();
const cors = require('cors');
const path = require('path');

const app = express();
const PORT = process.env.PORT || 3003;

// Middleware
app.use(cors());
app.use(express.json());
app.use((err, req, res, next) => {
  if (err instanceof SyntaxError && err.status === 400 && 'body' in err) {
    console.error('Bad JSON:', err.message);
    return res.status(400).send({ error: 'Malformed JSON payload' });
  }
  next();
});
app.use(express.static(path.join(__dirname, 'public')));

// Initialize Database
const dbPath = path.join(__dirname, 'watch_data.db');
const db = new sqlite3.Database(dbPath, (err) => {
  if (err) {
    console.error('Error opening database', err.message);
  } else {
    console.log('Connected to the SQLite database.');
    
    // Create Tables
    db.serialize(() => {
      db.run(`CREATE TABLE IF NOT EXISTS devices (
        device_id TEXT PRIMARY KEY,
        name TEXT,
        created_at DATETIME DEFAULT CURRENT_TIMESTAMP
      )`);

      db.run(`CREATE TABLE IF NOT EXISTS sensor_readings (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        device_id TEXT,
        timestamp DATETIME DEFAULT CURRENT_TIMESTAMP,
        step_count INTEGER,
        step_calories REAL,
        heart_rate INTEGER,
        spo2 INTEGER,
        accel_x REAL,
        accel_y REAL,
        accel_z REAL,
        is_tilted BOOLEAN,
        is_shaking BOOLEAN,
        battery_percent INTEGER,
        FOREIGN KEY (device_id) REFERENCES devices(device_id)
      )`);

      db.run(`CREATE TABLE IF NOT EXISTS locations (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        device_id TEXT,
        timestamp DATETIME DEFAULT CURRENT_TIMESTAMP,
        latitude REAL,
        longitude REAL,
        FOREIGN KEY (device_id) REFERENCES devices(device_id)
      )`);
    });
  }
});

// ==========================================
// API Endpoints
// ==========================================

// Register a new device
app.post('/api/devices', (req, res) => {
  const { device_id, name } = req.body;
  if (!device_id) return res.status(400).json({ error: 'device_id is required' });

  db.run(`INSERT OR IGNORE INTO devices (device_id, name) VALUES (?, ?)`, [device_id, name || 'Unknown Watch'], function(err) {
    if (err) return res.status(500).json({ error: err.message });
    res.json({ message: 'Device registered', device_id });
  });
});

// Post telemetry data (movement, health, battery) from the watch
app.post('/api/v1/watch/report', (req, res) => {
  const { 
    device, steps, calories, heartRate, spo2, 
    battery
  } = req.body;

  if (!device) return res.status(400).json({ error: 'device is required' });

  const sql = `INSERT INTO sensor_readings (
    device_id, step_count, step_calories, heart_rate, spo2, 
    battery_percent
  ) VALUES (?, ?, ?, ?, ?, ?)`;

  const params = [
    device, steps, calories, heartRate, spo2, battery
  ];

  db.run(sql, params, function(err) {
    if (err) return res.status(500).json({ error: err.message });
    res.json({ message: 'Telemetry data saved', id: this.lastID });
  });
});

// Get latest telemetry data
app.get('/api/telemetry/:device_id', (req, res) => {
  const { device_id } = req.params;
  db.get(`SELECT * FROM sensor_readings WHERE device_id = ? ORDER BY timestamp DESC LIMIT 1`, [device_id], (err, row) => {
    if (err) return res.status(500).json({ error: err.message });
    res.json(row || {});
  });
});

// Post location data
app.post('/api/location', (req, res) => {
  const { device_id, latitude, longitude } = req.body;
  if (!device_id || !latitude || !longitude) return res.status(400).json({ error: 'device_id, latitude, and longitude are required' });

  db.run(`INSERT INTO locations (device_id, latitude, longitude) VALUES (?, ?, ?)`, [device_id, latitude, longitude], function(err) {
    if (err) return res.status(500).json({ error: err.message });
    res.json({ message: 'Location saved', id: this.lastID });
  });
});

// Get latest location data
app.get('/api/location/:device_id', (req, res) => {
  const { device_id } = req.params;
  db.get(`SELECT * FROM locations WHERE device_id = ? ORDER BY timestamp DESC LIMIT 1`, [device_id], (err, row) => {
    if (err) return res.status(500).json({ error: err.message });
    res.json(row || {});
  });
});

// Get history of sensor readings (e.g., for charts)
app.get('/api/telemetry/:device_id/history', (req, res) => {
  const { device_id } = req.params;
  const limit = req.query.limit ? parseInt(req.query.limit) : 50;
  
  db.all(`SELECT * FROM sensor_readings WHERE device_id = ? ORDER BY timestamp DESC LIMIT ?`, [device_id, limit], (err, rows) => {
    if (err) return res.status(500).json({ error: err.message });
    res.json(rows);
  });
});

// Start the server
app.listen(PORT, () => {
  console.log(`Server is running on http://localhost:${PORT}`);
});
