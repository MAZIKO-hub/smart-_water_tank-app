const express = require('express');
const http = require('http');
const cors = require('cors');
const { Server } = require('socket.io');

const app = express();
const server = http.createServer(app);

const io = new Server(server, {
  cors: {
    origin: '*'
  }
});

const PORT = process.env.PORT || 3000;

const MAX_READINGS_IN_MEMORY = 500;
const DEVICE_OFFLINE_AFTER_MS = 10_000;


// ======================================================
// MIDDLEWARE
// ======================================================

app.use(cors());
app.use(express.json());
app.use(express.static('public'));


// ======================================================
// IN-MEMORY DATA
// ======================================================

// Sensor readings from MKR1010
let readings = [];

// Commands waiting for MKR1010
let pendingCommands = [];

// Last time MKR1010 sent a reading
let lastSeen = null;


// ======================================================
// MKR1010 -> SERVER
// RECEIVE SENSOR DATA
// ======================================================

app.post('/api/readings', (req, res) => {

  const { sensor1, sensor2 } = req.body;

  // Validate sensor values
  if (
    typeof sensor1 !== 'number' ||
    typeof sensor2 !== 'number'
  ) {
    return res.status(400).json({
      error: 'sensor1 and sensor2 must be numbers'
    });
  }

  const reading = {
    ts: Date.now(),
    sensor1: sensor1,
    sensor2: sensor2
  };

  // Store reading
  readings.push(reading);

  // Keep only the newest readings
  if (readings.length > MAX_READINGS_IN_MEMORY) {
    readings.shift();
  }

  // Update device status
  lastSeen = reading.ts;

  console.log(
    `Reading received -> Depth: ${sensor1} cm | Level: ${sensor2}%`
  );

  // Send reading immediately to dashboard
  io.emit('reading', reading);

  res.status(201).json({
    ok: true
  });
});


// ======================================================
// MKR1010 -> SERVER
// CHECK FOR ACTUATOR COMMAND
// ======================================================

app.get('/api/commands', (req, res) => {

  // No command waiting
  if (pendingCommands.length === 0) {
    return res.json({
      command: null
    });
  }

  // Take the oldest command
  const command = pendingCommands.shift();

  console.log(
    `Sending command to MKR1010 -> ${command.actuator}: ${command.state}`
  );

  res.json({
    command: command
  });
});


// ======================================================
// DASHBOARD -> SERVER
// GET SENSOR HISTORY
// ======================================================

app.get('/api/readings', (req, res) => {

  let limit = parseInt(req.query.limit);

  if (isNaN(limit)) {
    limit = 100;
  }

  limit = Math.min(
    Math.max(limit, 1),
    MAX_READINGS_IN_MEMORY
  );

  res.json(
    readings.slice(-limit)
  );
});


// ======================================================
// DASHBOARD -> SERVER
// SEND ACTUATOR COMMAND
// ======================================================

app.post('/api/commands', (req, res) => {

  const { actuator, state } = req.body;

  // We only have ONE actuator
  if (actuator !== 'actuator1') {
    return res.status(400).json({
      error: 'invalid actuator'
    });
  }

  // Only ON/OFF are allowed
  if (state !== 'on' && state !== 'off') {
    return res.status(400).json({
      error: 'invalid state'
    });
  }

  const command = {
    actuator: 'actuator1',
    state: state,
    createdAt: Date.now()
  };

  // Add command to queue
  pendingCommands.push(command);

  console.log(
    `Command queued -> ${command.state.toUpperCase()}`
  );

  // Notify dashboard
  io.emit('command_queued', {
    actuator: command.actuator,
    state: command.state
  });

  res.status(202).json({
    ok: true,
    queued: command
  });
});


// ======================================================
// DEVICE STATUS
// ======================================================

app.get('/api/status', (req, res) => {

  const online =
    lastSeen !== null &&
    (Date.now() - lastSeen) < DEVICE_OFFLINE_AFTER_MS;

  res.json({
    online: online,
    lastSeen: lastSeen
  });
});


// ======================================================
// SOCKET.IO
// ======================================================

io.on('connection', (socket) => {

  console.log(
    `Dashboard connected: ${socket.id}`
  );

  // Send recent history to newly connected dashboard
  socket.emit(
    'history',
    readings.slice(-100)
  );

  socket.on('disconnect', () => {

    console.log(
      `Dashboard disconnected: ${socket.id}`
    );

  });

});


// ======================================================
// START SERVER
// ======================================================

function startServer(port) {
  server.once('error', (err) => {
    if (err.code === 'EADDRINUSE') {
      const nextPort = port + 1;
      console.warn(`Port ${port} is in use. Retrying on port ${nextPort}...`);
      startServer(nextPort);
      return;
    }

    console.error('Failed to start server:', err);
    process.exit(1);
  });

  server.listen(port, '0.0.0.0', () => {
    console.log('');
    console.log('========================================');
    console.log('       MKR1010 WATER TANK SERVER');
    console.log('========================================');
    console.log(`Server running on port ${port}`);
    console.log(`Dashboard: http://localhost:${port}`);
    console.log('');
  });
}

startServer(PORT);