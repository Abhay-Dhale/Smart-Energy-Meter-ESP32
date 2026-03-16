#include <PZEM004Tv30.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <AsyncTCP.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2); // Use 0x3F if 0x27 doesn't work

// WiFi credentials
const char* ssid = "Abhay";
const char* password = "*********";

// PZEM Serial pins
#define PZEM_RX_PIN 16
#define PZEM_TX_PIN 17
#define RELAY_PIN 23
bool relayState = false;

// Create AsyncWebServer object on port 80
AsyncWebServer server(80);

// Initialize PZEM sensor
PZEM004Tv30 pzem(Serial2, PZEM_RX_PIN, PZEM_TX_PIN);

// Global variables to store sensor data
float voltage = 0.0;
float current = 0.0;
float power = 0.0;
float energy = 0.0;
float frequency = 0.0;
float pf = 0.0;

const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML>
<html>
<head>
  <title>ESP32 Power Monitor</title>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <link rel="stylesheet" href="https://cdnjs.cloudflare.com/ajax/libs/font-awesome/6.0.0/css/all.min.css">
  <style>
    body {
      font-family: Arial, sans-serif;
      margin: 0;
      padding: 20px;
      background-color: #f0f0f0;
    }
    .grid {
      display: grid;
      grid-template-columns: repeat(auto-fit, minmax(300px, 1fr));
      gap: 20px;
      max-width: 1200px;
      margin: 0 auto;
    }
    .card {
      background: white;
      border-radius: 15px;
      padding: 25px;
      box-shadow: 0 4px 8px rgba(0,0,0,0.1);
      display: flex;
      align-items: center;
      text-align: left;
    }
    .icon {
      font-size: 40px;
      margin-right: 25px;
      min-width: 50px;
      text-align: center;
    }
    .content {
      display: flex;
      flex-direction: column;
    }
    .label {
      font-size: 16px;
      color: #7f8c8d;
      margin-bottom: 5px;
      font-weight: bold;
    }
    .value {
      font-size: 24px;
      color: #2c3e50;
      display: flex;
      align-items: baseline;
    }
    .unit {
      font-size: 16px;
      color: #95a5a6;
      margin-left: 5px;
    }
    .fa-bolt { color: #f1c40f; }
    .fa-exchange-alt { color: #3498db; }
    .fa-plug { color: #e74c3c; }
    .fa-chart-line { color: #2ecc71; }
    .fa-wave-square { color: #9b59b6; }
    .fa-percent { color: #e67e22; }
    h1 {
      text-align: center;
      margin: 30px 0;
      color: #2c3e50;
    }
    .relay-btn {
      padding: 8px 16px;
      font-size: 16px;
      border: none;
      background-color: #3498db;
      color: white;
      border-radius: 8px;
      cursor: pointer;
    }
  </style>
  <script>
    function updateData() {
      var xhttp = new XMLHttpRequest();
      xhttp.onreadystatechange = function() {
        if (this.readyState == 4 && this.status == 200) {
          var data = JSON.parse(this.responseText);
          document.getElementById('voltage').innerHTML = data.voltage + '<span class="unit">V</span>';
          document.getElementById('current').innerHTML = data.current + '<span class="unit">A</span>';
          document.getElementById('power').innerHTML = data.power + '<span class="unit">W</span>';
          document.getElementById('energy').innerHTML = data.energy + '<span class="unit">kWh</span>';
          document.getElementById('frequency').innerHTML = data.frequency + '<span class="unit">Hz</span>';
          document.getElementById('pf').innerHTML = data.pf;
          document.getElementById('relay-btn').innerText = data.relay === "ON" ? "Turn OFF" : "Turn ON";
        }
      };
      xhttp.open("GET", "/data", true);
      xhttp.send();
    }

    function toggleRelay() {
      let btn = document.getElementById('relay-btn');
      let state = btn.innerText.includes("OFF") ? "off" : "on";
      var xhttp = new XMLHttpRequest();
      xhttp.open("GET", "/relay?state=" + state, true);
      xhttp.send();
      setTimeout(updateData, 500);
    }

    setInterval(updateData, 2000);
    window.onload = updateData;
  </script>
</head>
<body>
  <h1><i class="fas fa-plug"></i> ESP32 Power Monitor</h1>
  <div class="grid">
    <div class="card"><i class="fas fa-bolt icon"></i><div class="content"><div class="label">VOLTAGE</div><div class="value" id="voltage">%VOLTAGE%<span class="unit">V</span></div></div></div>
    <div class="card"><i class="fas fa-exchange-alt icon"></i><div class="content"><div class="label">CURRENT</div><div class="value" id="current">%CURRENT%<span class="unit">A</span></div></div></div>
    <div class="card"><i class="fas fa-plug icon"></i><div class="content"><div class="label">POWER</div><div class="value" id="power">%POWER%<span class="unit">W</span></div></div></div>
    <div class="card"><i class="fas fa-chart-line icon"></i><div class="content"><div class="label">ENERGY</div><div class="value" id="energy">%ENERGY%<span class="unit">kWh</span></div></div></div>
    <div class="card"><i class="fas fa-wave-square icon"></i><div class="content"><div class="label">FREQUENCY</div><div class="value" id="frequency">%FREQUENCY%<span class="unit">Hz</span></div></div></div>
    <div class="card"><i class="fas fa-percent icon"></i><div class="content"><div class="label">POWER FACTOR</div><div class="value" id="pf">%PF%</div></div></div>
    <div class="card"><i class="fas fa-power-off icon" style="color:#e74c3c;"></i><div class="content"><div class="label">RELAY</div><button id="relay-btn" class="relay-btn" onclick="toggleRelay()">Toggle</button></div></div></div>
  </div>
</body>
</html>
)rawliteral";

String processor(const String& var) {
  if(var == "VOLTAGE") return isnan(voltage) ? "Error" : String(voltage, 1);
  else if(var == "CURRENT") return isnan(current) ? "Error" : String(current, 2);
  else if(var == "POWER") return isnan(power) ? "Error" : String(power, 1);
  else if(var == "ENERGY") return isnan(energy) ? "Error" : String(energy, 3);
  else if(var == "FREQUENCY") return isnan(frequency) ? "Error" : String(frequency, 1);
  else if(var == "PF") return isnan(pf) ? "Error" : String(pf, 2);
  return String();
}

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW); // Start with relay ON
  relayState = true;

  lcd.init();
  lcd.backlight();

  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nConnected to WiFi");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());

  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send_P(200, "text/html", index_html, processor);
  });

  server.on("/data", HTTP_GET, [](AsyncWebServerRequest *request){
    String json = "{";
    json += "\"voltage\":\"" + String(isnan(voltage) ? "Error" : String(voltage, 1)) + "\",";
    json += "\"current\":\"" + String(isnan(current) ? "Error" : String(current, 2)) + "\",";
    json += "\"power\":\"" + String(isnan(power) ? "Error" : String(power, 1)) + "\",";
    json += "\"energy\":\"" + String(isnan(energy) ? "Error" : String(energy, 3)) + "\",";
    json += "\"frequency\":\"" + String(isnan(frequency) ? "Error" : String(frequency, 1)) + "\",";
    json += "\"pf\":\"" + String(isnan(pf) ? "Error" : String(pf, 2)) + "\",";
    json += "\"relay\":\"" + String(relayState ? "ON" : "OFF") + "\"";
    json += "}";
    request->send(200, "application/json", json);
  });

  server.on("/relay", HTTP_GET, [](AsyncWebServerRequest *request){
    if (request->hasParam("state")) {
      String state = request->getParam("state")->value();
      if (state == "on") {
        digitalWrite(RELAY_PIN, HIGH);
        relayState = true;
      } else {
        digitalWrite(RELAY_PIN, LOW);
        relayState = false;
      }
    }
    request->send(200, "text/plain", relayState ? "ON" : "OFF");
  });

  server.begin();
}

void loop() {
  voltage = pzem.voltage();
  current = pzem.current();
  power = pzem.power();
  energy = pzem.energy();
  frequency = pzem.frequency();
  pf = pzem.pf();

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("V:");
  lcd.print(voltage, 1);
  lcd.print(" I:");
  lcd.print(current, 1);

  lcd.setCursor(0, 1);
  lcd.print("P:");
  lcd.print(power, 1);
  lcd.print(" PF:");
  lcd.print(pf, 2);

  Serial.print("Voltage: "); Serial.print(voltage); Serial.print(" V, ");
  Serial.print("Current: "); Serial.print(current); Serial.print(" A, ");
  Serial.print("Power: "); Serial.print(power); Serial.print(" W, ");
  Serial.print("Energy: "); Serial.print(energy); Serial.print(" kWh, ");
  Serial.print("Frequency: "); Serial.print(frequency); Serial.print(" Hz, ");
  Serial.print("PF: "); Serial.println(pf);

  delay(2000);
}