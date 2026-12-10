// ======================================================
// SOCKET.IO
// ======================================================

const socket = io();


// ======================================================
// HTML ELEMENTS
// ======================================================

const sensor1El =
  document.getElementById('sensor1-value');

const sensor2El =
  document.getElementById('sensor2-value');

const waterEl =
  document.getElementById('water');

const tankPercentageEl =
  document.getElementById('tank-percentage');

const statusEl =
  document.getElementById('status');

const statusTextEl =
  document.getElementById('status-text');

const feedbackEl =
  document.getElementById('command-feedback');


// ======================================================
// CHART
// ======================================================

const ctx =
  document
    .getElementById('chart')
    .getContext('2d');


const chart = new Chart(ctx, {

  type: 'line',

  data: {

    labels: [],

    datasets: [

      {
        label: 'Water Depth (cm)',
        data: [],
        borderColor: '#4f8cff',
        tension: 0.3,
        pointRadius: 0
      },

      {
        label: 'Water Level (%)',
        data: [],
        borderColor: '#2ecc71',
        tension: 0.3,
        pointRadius: 0
      }

    ]

  },

  options: {

    responsive: true,

    animation: false,

    scales: {

      x: {
        ticks: {
          maxTicksLimit: 6
        }
      },

      y: {
        beginAtZero: true
      }

    }

  }

});


const MAX_POINTS = 60;


// ======================================================
// UPDATE TANK
// ======================================================

function updateTank(level) {

  // Keep level between 0 and 100
  level = Math.max(
    0,
    Math.min(100, Number(level))
  );

  // Change water height
  waterEl.style.height = `${level}%`;

  // Update percentage inside tank
  tankPercentageEl.textContent =
    `${level.toFixed(0)}%`;

}


// ======================================================
// UPDATE SENSOR DISPLAY
// ======================================================

function updateSensorDisplay(reading) {

  const depth =
    Number(reading.sensor1);

  const level =
    Number(reading.sensor2);


  sensor1El.textContent =
    depth.toFixed(1);

  sensor2El.textContent =
    level.toFixed(0);


  // Update tank
  updateTank(level);

}


// ======================================================
// ADD READING TO CHART
// ======================================================

function addReadingToChart(reading) {

  const label =
    new Date(reading.ts)
      .toLocaleTimeString();


  chart.data.labels.push(label);

  chart.data.datasets[0].data.push(
    reading.sensor1
  );

  chart.data.datasets[1].data.push(
    reading.sensor2
  );


  if (
    chart.data.labels.length >
    MAX_POINTS
  ) {

    chart.data.labels.shift();

    chart.data.datasets.forEach(
      dataset => dataset.data.shift()
    );

  }

}


// ======================================================
// LIVE READING
// ======================================================

function showReading(reading) {

  updateSensorDisplay(reading);

  addReadingToChart(reading);

  chart.update('none');

}


// ======================================================
// HISTORY
// ======================================================

socket.on('history', (history) => {

  chart.data.labels = [];

  chart.data.datasets[0].data = [];
  chart.data.datasets[1].data = [];


  const recentHistory =
    history.slice(-MAX_POINTS);


  recentHistory.forEach(
    reading => {

      addReadingToChart(reading);

    }
  );


  // Display latest reading
  if (recentHistory.length > 0) {

    const latest =
      recentHistory[
        recentHistory.length - 1
      ];

    updateSensorDisplay(latest);

  }


  chart.update('none');

});


// ======================================================
// LIVE DATA FROM MKR1010
// ======================================================

socket.on('reading', (reading) => {

  showReading(reading);

});


// ======================================================
// COMMAND FEEDBACK
// ======================================================

socket.on(
  'command_queued',
  ({ actuator, state }) => {

    if (actuator !== 'actuator1') {
      return;
    }


    if (state === 'on') {

      feedbackEl.textContent =
        'Pump ON command queued';

    }

    else {

      feedbackEl.textContent =
        'Pump OFF command queued';

    }

  }
);


// ======================================================
// DEVICE STATUS
// ======================================================

async function pollStatus() {

  try {

    const response =
      await fetch('/api/status');

    const data =
      await response.json();


    if (data.online) {

      statusEl.classList.add('online');

      statusEl.classList.remove('offline');

      statusTextEl.textContent =
        'Device online';

    }

    else {

      statusEl.classList.remove('online');

      statusEl.classList.add('offline');

      statusTextEl.textContent =
        'Device offline';

    }

  }

  catch {

    statusEl.classList.remove('online');

    statusEl.classList.add('offline');

    statusTextEl.textContent =
      'Server unreachable';

  }

}


pollStatus();

setInterval(
  pollStatus,
  3000
);


// ======================================================
// SEND PUMP COMMAND
// ======================================================

async function sendCommand(state) {

  try {

    feedbackEl.textContent =
      'Sending command...';


    const response =
      await fetch('/api/commands', {

        method: 'POST',

        headers: {
          'Content-Type': 'application/json'
        },

        body: JSON.stringify({

          actuator: 'actuator1',

          state: state

        })

      });


    const data =
      await response.json();


    if (!response.ok) {

      feedbackEl.textContent =
        data.error || 'Command failed';

      return;

    }


    if (state === 'on') {

      feedbackEl.textContent =
        'Pump ON command queued';

    }

    else {

      feedbackEl.textContent =
        'Pump OFF command queued';

    }

  }

  catch {

    feedbackEl.textContent =
      'Failed to connect to server';

  }

}


// ======================================================
// BUTTONS
// ======================================================

document
  .getElementById('actuator1-on')
  .onclick = () => {

    sendCommand('on');

  };


document
  .getElementById('actuator1-off')
  .onclick = () => {

    sendCommand('off');

  };