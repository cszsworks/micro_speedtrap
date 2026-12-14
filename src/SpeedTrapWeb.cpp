
#include "SpeedtrapWeb.h"

#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <math.h>

static WebServer server(80);
static Preferences preferences;

static SpeedtrapData* trap = nullptr;

static const char* AP_SSID = "MicroSpeedtrap";
static const char* AP_PASSWORD = "speedtrap123";

// -------------------------
// HTML interface
// -------------------------

static const char INDEX_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="hu">
<head>
<meta charset="UTF-8">
<meta name="viewport"
      content="width=device-width, initial-scale=1">

<title>Micro Speedtrap</title>

<style>
    * { box-sizing: border-box; }

    body {
        background: #101216;
        color: #eeeeee;
        font-family: Arial, sans-serif;
        max-width: 650px;
        margin: auto;
        padding: 20px;
    }

    h1 { font-size: 25px; }

    .card {
        background: #1c2027;
        border: 1px solid #343943;
        border-radius: 12px;
        padding: 18px;
        margin-bottom: 12px;
    }

    .grid {
        display: grid;
        grid-template-columns: 1fr 1fr;
        gap: 12px;
    }

    .label {
        color: #9da5b3;
        font-size: 13px;
    }

    .speed {
        font-size: 52px;
        font-weight: bold;
        margin: 10px 0;
    }

    .value {
        font-size: 27px;
        font-weight: bold;
        margin: 8px 0;
    }

    .detected { color: #43d68b; }
    .clear { color: #9da5b3; }
    .error { color: #ff6969; }

    input, button {
        width: 100%;
        padding: 12px;
        border-radius: 7px;
        border: 1px solid #444;
        font-size: 16px;
        margin: 7px 0 12px;
    }

    input {
        background: #111318;
        color: white;
    }

    button {
        background: #306ed1;
        color: white;
        border: none;
        cursor: pointer;
    }

    .secondary {
        background: #343943;
    }
</style>
</head>

<body>

<h1>Micro Speedtrap</h1>
<p id="connection" class="label">Connecting...</p>

<div class="card">
    <div class="label">Utolsó mért sebesség</div>
    <div class="speed">
        <span id="speed">0.00</span>
        <small style="font-size:20px">km/h</small>
    </div>

    <div>Irány: <span id="direction">-</span></div>

    <div class="label">
        Mérési idő: <span id="elapsed">0</span> ms
    </div>

    <p id="measurementState">Várakozás</p>
</div>

<div class="grid">

    <div class="card">
        <div class="label">Sensor 1</div>

        <div class="value">
            <span id="distance1">-</span> mm
        </div>

        <div class="label">
            Alapérték: <span id="baseline1">-</span> mm
        </div>

        <p id="status1">-</p>
    </div>

    <div class="card">
        <div class="label">Sensor 2</div>

        <div class="value">
            <span id="distance2">-</span> mm
        </div>

        <div class="label">
            Alapérték: <span id="baseline2">-</span> mm
        </div>

        <p id="status2">-</p>
    </div>

</div>

<div class="card">
    <div class="label">Összes áthaladás</div>
    <div class="value" id="count">0</div>

    <button class="secondary" onclick="resetCount()">
        Számláló nullázása
    </button>
</div>

<div class="card">

    <h3>Beállítások</h3>

    <label>Szenzorok távolsága (mm)</label>
    <input id="sensorDistance"
           type="number" min="1" max="5000" step="0.1">

    <label>Érzékelési küszöb (mm)</label>
    <input id="threshold"
           type="number" min="3" max="200" step="0.5">

    <button onclick="saveSettings()">
        Beállítások mentése
    </button>

    <div id="message" class="label"></div>

</div>

<script>

let settingsLoaded = false;

function setText(id, value) {
    document.getElementById(id).textContent = value;
}

function updateSensorStatus(id, detected, valid) {
    const element = document.getElementById(id);

    if (!valid) {
        element.textContent = "Érvénytelen mérés";
        element.className = "error";
    } else {
        element.textContent = detected
            ? "Objektum érzékelve"
            : "Szabad";

        element.className = detected
            ? "detected"
            : "clear";
    }
}

async function updateStatus() {
    try {
        const response = await fetch("/api/status", {
            cache: "no-store"
        });

        if (!response.ok) throw new Error();

        const d = await response.json();

        setText("connection", "ESP32 csatlakoztatva");

        setText("speed", d.speed.toFixed(2));
        setText("elapsed", d.elapsed.toFixed(2));
        setText("direction", d.direction);
        setText("count", d.count);

        setText("distance1", d.valid1 ? d.distance1 : "-");
        setText("distance2", d.valid2 ? d.distance2 : "-");

        setText("baseline1", d.baseline1.toFixed(1));
        setText("baseline2", d.baseline2.toFixed(1));

        updateSensorStatus(
            "status1", d.detected1, d.valid1
        );

        updateSensorStatus(
            "status2", d.detected2, d.valid2
        );

        setText(
            "measurementState",
            d.pending
                ? "Áthaladás folyamatban..."
                : "Várakozás"
        );

        if (!settingsLoaded) {
            document.getElementById(
                "sensorDistance"
            ).value = d.sensorDistance;

            document.getElementById(
                "threshold"
            ).value = d.threshold;

            settingsLoaded = true;
        }

    } catch (error) {
        setText("connection", "Kapcsolat megszakadt");
    } finally {
        setTimeout(updateStatus, 250);
    }
}

async function saveSettings() {
    const distance =
        document.getElementById("sensorDistance").value;

    const threshold =
        document.getElementById("threshold").value;

    const params = new URLSearchParams({
        distance: distance,
        threshold: threshold
    });

    try {
        const response = await fetch("/api/settings", {
            method: "POST",
            body: params
        });

        setText("message", await response.text());

    } catch (error) {
        setText("message", "Kapcsolati hiba");
    }
}

async function resetCount() {
    try {
        await fetch("/api/reset", {
            method: "POST"
        });
    } catch (error) {
        setText("message", "Kapcsolati hiba");
    }
}

updateStatus();

</script>

</body>
</html>
)HTML";

// -------------------------
// JSON API
// -------------------------

static void handleStatus() {
    String json;

    json.reserve(512);

    json = "{";

    json += "\"distance1\":" + String(trap->distance1);
    json += ",\"distance2\":" + String(trap->distance2);

    json += ",\"baseline1\":" + String(trap->baseline1, 2);
    json += ",\"baseline2\":" + String(trap->baseline2, 2);

    json += ",\"detected1\":";
    json += trap->detected1 ? "true" : "false";

    json += ",\"detected2\":";
    json += trap->detected2 ? "true" : "false";

    json += ",\"valid1\":";
    json += trap->valid1 ? "true" : "false";

    json += ",\"valid2\":";
    json += trap->valid2 ? "true" : "false";

    json += ",\"pending\":";
    json += trap->measurementPending ? "true" : "false";

    json += ",\"speed\":" + String(trap->lastSpeedKmh, 3);
    json += ",\"elapsed\":" + String(trap->lastElapsedMs, 3);

    json += ",\"count\":" + String(trap->passCount);

    json += ",\"direction\":\"" + trap->direction + "\"";

    json += ",\"sensorDistance\":";
    json += String(trap->sensorDistanceMm, 2);

    json += ",\"threshold\":";
    json += String(trap->detectionThresholdMm, 2);

    json += "}";

    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", json);
}

// -------------------------
// Settings
// -------------------------

static void handleSettings() {
    if (!server.hasArg("distance") ||
        !server.hasArg("threshold")) {

        server.send(400, "text/plain", "Missing parameters");
        return;
    }

    if (trap->measurementPending ||
        trap->detected1 || trap->detected2) {

        server.send(
            409,
            "text/plain",
            "Wait until both sensors are clear"
        );
        return;
    }

    float distance = server.arg("distance").toFloat();
    float threshold = server.arg("threshold").toFloat();

    if (!isfinite(distance) ||
        !isfinite(threshold) ||
        distance < 1 ||
        distance > 5000 ||
        threshold < 3 ||
        threshold > 200 ||
        threshold >= trap->baseline1 ||
        threshold >= trap->baseline2) {

        server.send(400, "text/plain", "Invalid settings");
        return;
    }

    trap->sensorDistanceMm = distance;
    trap->detectionThresholdMm = threshold;

    preferences.putFloat("distance", distance);
    preferences.putFloat("threshold", threshold);

    Serial.printf(
        "Settings saved: %.1f mm, threshold %.1f mm\n",
        distance,
        threshold
    );

    server.send(200, "text/plain", "Settings saved");
}

static void handleReset() {
    trap->passCount = 0;
    trap->lastSpeedKmh = 0;
    trap->lastElapsedMs = 0;
    trap->direction = "-";

    server.send(200, "text/plain", "Counter reset");
}

// -------------------------
// Web server initialization
// -------------------------

void setupWebServer(SpeedtrapData& data) {
    trap = &data;

    preferences.begin("speedtrap", false);

    trap->sensorDistanceMm =
        preferences.getFloat("distance", 100.0f);

    trap->detectionThresholdMm =
        preferences.getFloat("threshold", 15.0f);

    if (!isfinite(trap->sensorDistanceMm) ||
        trap->sensorDistanceMm < 1 ||
        trap->sensorDistanceMm > 5000) {

        trap->sensorDistanceMm = 100.0f;
    }

    float maxThreshold = min(
        trap->baseline1,
        trap->baseline2
    );

    if (!isfinite(trap->detectionThresholdMm) ||
        trap->detectionThresholdMm < 3 ||
        trap->detectionThresholdMm >= maxThreshold) {

        trap->detectionThresholdMm = min(
            15.0f,
            maxThreshold * 0.5f
        );
    }

    WiFi.mode(WIFI_AP);

    if (!WiFi.softAP(AP_SSID, AP_PASSWORD)) {
        Serial.println("WiFi AP startup failed!");
        return;
    }

    Serial.println("WiFi access point started");
    Serial.print("SSID: ");
    Serial.println(AP_SSID);

    Serial.print("IP address: ");
    Serial.println(WiFi.softAPIP());

    server.on("/", HTTP_GET, []() {
        server.send_P(200, "text/html", INDEX_HTML);
    });

    server.on("/api/status", HTTP_GET, handleStatus);
    server.on("/api/settings", HTTP_POST, handleSettings);
    server.on("/api/reset", HTTP_POST, handleReset);

    server.begin();

    Serial.println("HTTP server started");
}

void handleWebServer() {
    server.handleClient();
}
