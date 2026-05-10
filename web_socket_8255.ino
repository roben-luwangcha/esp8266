#include <ESP8266WiFi.h>
#include <ESPAsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <EEPROM.h>

// WIFI
const char* ssid = "Airtel__147";
const char* password = "P@nther355#";

// SERVER + WEBSOCKET
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

// LED CONFIG
#define LED_COUNT 3
int ledPins[LED_COUNT] = {D1, D2, D3};
int brightness[LED_COUNT];

// EEPROM TIMEOUT CONFIG
#define EEPROM_SIZE 20
bool stateChanged = false;
unsigned long lastChangeTime = 0;
const unsigned long EEPROM_SAVE_DELAY = 5000; // Wait 5 seconds after last change to save

// ================== HTML UI ==================
const char webpage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no">
<title>Smart Home Control</title>
<style>
  :root {
    --bg-color: #0f172a;
    --card-bg: #1e293b;
    --accent: #38bdf8;
    --accent-glow: rgba(56, 189, 248, 0.5);
    --text-main: #f8fafc;
    --text-muted: #94a3b8;
  }
  
  body {
    background-color: var(--bg-color);
    color: var(--text-main);
    font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif;
    margin: 0;
    padding: 20px;
    display: flex;
    flex-direction: column;
    align-items: center;
    -webkit-font-smoothing: antialiased;
  }

  h2 {
    font-weight: 600;
    margin-bottom: 30px;
    letter-spacing: 0.5px;
    text-align: center;
  }

  .grid {
    display: grid;
    gap: 24px;
    grid-template-columns: repeat(auto-fit, minmax(300px, 1fr));
    width: 100%;
    max-width: 1000px;
  }

  .card {
    background: var(--card-bg);
    padding: 25px;
    border-radius: 24px;
    box-shadow: 0 10px 30px rgba(0,0,0,0.2);
    border: 1px solid rgba(255,255,255,0.05);
    transition: transform 0.2s ease;
  }

  .card-header {
    display: flex;
    align-items: center;
    margin-bottom: 20px;
  }

  .card-title {
    font-size: 1.25rem;
    margin: 0;
    font-weight: 600;
    display: flex;
    align-items: center;
    gap: 12px;
  }

  /* Custom Sleek Slider */
  .slider-container {
    position: relative;
    width: 100%;
    height: 44px;
    border-radius: 22px;
    background: rgba(255,255,255,0.05);
    overflow: hidden;
    box-shadow: inset 0 2px 4px rgba(0,0,0,0.2);
  }

  .slider-fill {
    position: absolute;
    top: 0;
    left: 0;
    height: 100%;
    background: var(--accent);
    width: 0%;
    pointer-events: none;
    transition: width 0.1s ease-out;
    box-shadow: 0 0 20px var(--accent-glow);
  }

  input[type=range] {
    -webkit-appearance: none;
    width: 100%;
    height: 100%;
    background: transparent;
    position: absolute;
    top: 0;
    left: 0;
    margin: 0;
    outline: none;
    z-index: 2;
    cursor: pointer;
  }

  /* Invisible thumb so it acts like a touch area */
  input[type=range]::-webkit-slider-thumb {
    -webkit-appearance: none;
    width: 44px;
    height: 44px;
    border-radius: 50%;
    background: transparent;
    cursor: pointer;
  }
  
  input[type=range]::-moz-range-thumb {
    width: 44px;
    height: 44px;
    border-radius: 50%;
    background: transparent;
    cursor: pointer;
    border: none;
  }

  .value-display {
    text-align: right;
    font-size: 0.85rem;
    color: var(--text-muted);
    margin-top: 12px;
    font-variant-numeric: tabular-nums;
  }

  .btn-group {
    display: flex;
    gap: 12px;
    margin-top: 24px;
  }

  button {
    flex: 1;
    padding: 14px;
    border: none;
    border-radius: 16px;
    font-weight: 600;
    font-size: 0.9rem;
    cursor: pointer;
    transition: all 0.2s ease;
    background: rgba(255,255,255,0.05);
    color: var(--text-main);
  }

  button:active { transform: scale(0.96); }
  button:hover { background: rgba(255,255,255,0.1); }

  button.btn-on {
    background: rgba(56, 189, 248, 0.15);
    color: var(--accent);
  }
  button.btn-on:hover { background: rgba(56, 189, 248, 0.25); }

  button.btn-off {
    background: rgba(244, 63, 94, 0.15);
    color: #fb7185;
  }
  button.btn-off:hover { background: rgba(244, 63, 94, 0.25); }

  /* SVG Icons */
  svg { stroke: var(--accent); }
</style>
</head>
<body>

  <h2>Smart Lighting</h2>
  <div id="controls" class="grid"></div>

<script>
let ws = new WebSocket(`ws://${location.host}/ws`);
let values = [0, 0, 0];

// SVG Bulb Icon
const bulbIcon = `<svg width="24" height="24" viewBox="0 0 24 24" fill="none" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M15 14c.2-1 .7-1.7 1.5-2.5 1-.9 1.5-2.2 1.5-3.5A6 6 0 0 0 6 8c0 1 .2 2.2 1.5 3.5.7.9 1.3 1.5 1.5 2.5"/><path d="M9 18h6"/><path d="M10 22h4"/></svg>`;

function initUI() {
  let html = "";
  for(let i = 0; i < 3; i++) {
    html += `
    <div class="card">
      <div class="card-header">
        <h3 class="card-title">${bulbIcon} Zone ${i+1}</h3>
      </div>
      
      <div class="slider-container">
        <div id="fill${i}" class="slider-fill"></div>
        <input type="range" id="slider${i}" value="0" min="0" max="1023" oninput="handleInput(${i}, this.value)">
      </div>
      
      <div id="prog${i}" class="value-display">0% &nbsp;&bull;&nbsp; 0/1023</div>
      
      <div class="btn-group">
        <button class="btn-off" onclick="handleInput(${i},0)">Turn Off</button>
        <button class="btn-on" onclick="handleInput(${i},1023)">Max</button>
      </div>
    </div>`;
  }
  document.getElementById("controls").innerHTML = html;
}

function handleInput(ch, val) {
  ws.send(ch + ":" + val);
  updateUIElement(ch, val);
}

function updateUIElement(i, val) {
  let percent = Math.round(val / 1023 * 100);
  
  let slider = document.getElementById(`slider${i}`);
  let fill = document.getElementById(`fill${i}`);
  let prog = document.getElementById(`prog${i}`);

  if (document.activeElement !== slider) {
    slider.value = val;
  }
  
  fill.style.width = percent + "%";
  prog.innerHTML = `${percent}% &nbsp;&bull;&nbsp; ${val}/1023`;
}

ws.onopen = () => { console.log("Connected to WebSocket"); };

ws.onmessage = (event) => {
  values = JSON.parse(event.data);
  values.forEach((val, i) => {
    updateUIElement(i, val);
  });
};

window.onload = initUI;
</script>
</body>
</html>
)rawliteral";
// ============================================

// SEND STATE TO ALL CLIENTS
void notifyClients() {
  String json = "[";
  for(int i=0; i<LED_COUNT; i++){
    json += brightness[i];
    if(i < LED_COUNT-1) json += ",";
  }
  json += "]";
  ws.textAll(json);
}

// HANDLE WEBSOCKET MESSAGE
void handleWebSocketMessage(void *arg, uint8_t *data, size_t len) {
  AwsFrameInfo *info = (AwsFrameInfo*)arg;

  if (info->final && info->index == 0 && info->len == len) {
    String msg = "";
    for (size_t i = 0; i < len; i++) {
      msg += (char) data[i];
    }

    int ch = msg.substring(0,1).toInt();
    int val = msg.substring(2).toInt();

    if(ch >= 0 && ch < LED_COUNT){
      brightness[ch] = val;
      analogWrite(ledPins[ch], val);

      // Write to RAM buffer, but do NOT commit to flash here
      EEPROM.write(ch, val / 4); 
      
      // Flag that we need to save to flash later
      stateChanged = true;
      lastChangeTime = millis();

      notifyClients();
    }
  }
}

// WEBSOCKET EVENTS
void onEvent(AsyncWebSocket *server, AsyncWebSocketClient *client,
             AwsEventType type, void *arg, uint8_t *data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    notifyClients(); 
  } else if (type == WS_EVT_DATA) {
    handleWebSocketMessage(arg, data, len);
  }
}

// SETUP
// SETUP
void setup() {
  Serial.begin(115200);
  EEPROM.begin(EEPROM_SIZE);

  // --- ADD THIS LINE BACK ---
  analogWriteRange(1023); 
  // --------------------------

  // INIT LEDS
  for(int i=0; i<LED_COUNT; i++){
    pinMode(ledPins[i], OUTPUT);
    brightness[i] = EEPROM.read(i) * 4;
    
    // Safety check in case EEPROM is uninitialized
    if(brightness[i] > 1023) brightness[i] = 0; 
    
    analogWrite(ledPins[i], brightness[i]);
  }

  // WIFI CONNECT
  WiFi.begin(ssid, password);
  Serial.print("Connecting...");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nConnected!");
  Serial.println(WiFi.localIP());

  // WEBSOCKET
  ws.onEvent(onEvent);
  server.addHandler(&ws);

  // ROUTE
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send_P(200, "text/html", webpage);
  });

  server.begin();
}

// LOOP
void loop() {
  // Required to prevent memory leaks from disconnected clients
  ws.cleanupClients(); 

  // Save to EEPROM only if 5 seconds have passed since the last slider movement
  if (stateChanged && (millis() - lastChangeTime > EEPROM_SAVE_DELAY)) {
    EEPROM.commit();
    stateChanged = false;
    Serial.println("State saved to EEPROM");
  }
}