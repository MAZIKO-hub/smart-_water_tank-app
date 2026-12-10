# MKR1010 Web App Bridge

A Node.js + Express + Socket.io dashboard that receives sensor data from an
Arduino MKR WiFi 1010 over plain HTTP, displays it live, and lets you send
actuator commands back to the board.

## How it maps to the assignment

- **Serial communication module mark**: covered by the MKR1010's built-in
  WiFi (WiFiNINA) — no extra module needed.
- **"Interfacing the system to a programming-based interface" mark**: this
  whole project. The dashboard in `public/` is the website; `server.js` is
  the bridge that talks to the board.

## Running it

```bash
npm install
npm start
```

Server starts at `http://localhost:3000`. Open that in a browser to see the
dashboard (it'll show "Device offline" until the board starts posting).

## Wiring up the MKR1010

1. Install libraries in Arduino IDE: **WiFiNINA**, **ArduinoHttpClient**, **Arduino_JSON**.
2. Open `arduino_example/mkr1010_webapp_bridge.ino`, set your WiFi SSID/password.
3. Find your laptop's LAN IP (`ipconfig` / `ifconfig`) and set it as `serverAddress`
   — make sure the board and laptop are on the **same WiFi network**.
4. Upload the sketch. Watch the Serial Monitor for `POST /api/readings -> 201`.
5. Replace the placeholder `analogRead(...)` calls and pin numbers with your
   actual sensors/actuators once your group finalizes the component list.

## API reference

| Method | Path             | Who calls it       | Purpose                                  |
|--------|------------------|---------------------|-------------------------------------------|
| POST   | `/api/readings`  | MKR1010             | Push a new sensor reading                 |
| GET    | `/api/readings`  | Dashboard           | Fetch recent history for the chart        |
| GET    | `/api/commands`  | MKR1010 (polls)     | Fetch + clear queued actuator commands    |
| POST   | `/api/commands`  | Dashboard           | Queue an actuator command                 |
| GET    | `/api/status`    | Dashboard           | Online/offline check for the status light |

## Next steps worth doing before the demo

- Swap the in-memory `readings` array for a small SQLite file if you want the
  data to survive a restart — useful for pulling graphs into your report's
  Results section. Happy to wire that in.
- If your network setup is flaky on demo day, Option A (web server hosted
  directly on the board) is a good fallback — ask and I'll put together that
  version too.
- Once you've picked real sensors/actuators, tell me their names/units and
  I'll update the field names, ranges, and dashboard labels to match.
