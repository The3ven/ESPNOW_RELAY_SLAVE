#include <espnow.h>
#include <ElegantOTA.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>

/* ================= DEBUG CONTROL ================= */
#define DEBUG_ENABLE 1
#if DEBUG_ENABLE
#define DBG_BEGIN() Serial.begin(74880)
#define DBG_PRINT(x) Serial.print(x)
#define DBG_PRINTLN(x) Serial.println(x)
#else
#define DBG_BEGIN()
#define DBG_PRINT(x)
#define DBG_PRINTLN(x)
#endif
/* ================================================= */

#define RELAY_PIN D5
#define LED_PIN D4 // active LOW

// [WIFI] MAC: A8:48:FA:C0:A1:FB <- OWN MAC
// [WIFI] MAC: 44:17:93:15:F0:CA <- MASTER MAC


uint8_t masterMAC[] = {0x44, 0x17, 0x93, 0x15, 0xF0, 0xCA};

/* ================= PROTOCOL ================= */
struct Message
{
  bool relayState;
  bool sync;
  uint8_t seq;
};

Message msg = {false, false, 0};

volatile bool rxFlag = false;
volatile int last_msg_seq = 0;
volatile bool txFlag = false;

const char *apSSID = "Relay-Control";
const char *apPASS = "12345678";

/* ================= SERVER ================= */

ESP8266WebServer server(80);

/* ================= LED ================= */

void blinkReceive()
{
  for (int i = 0; i < 2; i++)
  {
    digitalWrite(LED_PIN, LOW);
    delay(100);
    digitalWrite(LED_PIN, HIGH);
    delay(100);
  }
}

void blinkSend()
{
  digitalWrite(LED_PIN, LOW);
  delay(400);
  digitalWrite(LED_PIN, HIGH);
}

/* ================= CALLBACKS ================= */

void onReceive(uint8_t *, uint8_t *data, uint8_t len)
{
  if (len == sizeof(Message))
  {
    memcpy(&msg, data, sizeof(Message));
    rxFlag = true;
  }
}

/* ================= ON-SEND ================= */

void onSend(uint8_t *, uint8_t)
{
  txFlag = true;
}

/* ================= SEND ================= */

void sendState()
{
  msg.relayState = digitalRead(RELAY_PIN);
  esp_now_send(masterMAC, (uint8_t *)&msg, sizeof(Message));
}

/* ================= HTML PAGE ================= */

/* ================= HTML PAGE ================= */
String webPage()
{
  String page = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>ESP8266 Fan Control</title>

<style>
body{
  font-family: Arial, sans-serif;
  text-align:center;
  margin-top:40px;
}

/* FAN CASING */
.fan-wrap{
  width:220px;
  height:220px;
  margin:20px auto;
  border-radius:50%;
  background:radial-gradient(#ddd,#aaa);
  box-shadow: inset 0 0 15px rgba(0,0,0,.4);
  position:relative;
}

/* ROTOR */
.rotor{
  width:100%;
  height:100%;
  position:absolute;
  top:50%;
  left:50%;
  transform:translate(-50%,-50%);
}

.spin{
  animation:spin .7s linear infinite;
}

@keyframes spin{
  from{transform:translate(-50%,-50%) rotate(0deg);}
  to{transform:translate(-50%,-50%) rotate(360deg);}
}

/* BLADE */
.blade{
  position:absolute;
  width:90px;
  height:26px;
  top:50%;
  left:50%;
  transform-origin:0% 50%;
  background:linear-gradient(to right,#555,#999);
  border-radius:0 40px 40px 0;
  box-shadow: inset -2px -2px 6px rgba(0,0,0,.4);
}

/* 3 BLADES */
.b1{ transform:translate(0,-50%) rotate(0deg); }
.b2{ transform:translate(0,-50%) rotate(120deg); }
.b3{ transform:translate(0,-50%) rotate(240deg); }

/* HUB */
.hub{
  width:28px;
  height:28px;
  background:radial-gradient(#444,#111);
  border-radius:50%;
  position:absolute;
  top:50%;
  left:50%;
  transform:translate(-50%,-50%);
  box-shadow:0 0 6px rgba(0,0,0,.6);
  z-index:10;
}

/* BUTTONS */
button{
  width:140px;
  height:55px;
  font-size:18px;
  margin:10px;
  border:none;
  border-radius:6px;
  background:#333;
  color:white;
}
</style>
</head>

<script>
setInterval(() => {
  fetch("/status")
    .then(r => r.text())
    .then(s => {
      const rotor = document.getElementById("rotor");
      const status = document.querySelector("b");

      if (s === "1") {
        rotor.classList.add("spin");
        status.innerText = "ON";
      } else {
        rotor.classList.remove("spin");
        status.innerText = "OFF";
      }
    });
}, 1000);
</script>


<body>

<h2>ESP8266 Fan Control</h2>
<p>Status: <b>)rawliteral";

  page += (msg.relayState ? "ON" : "OFF");

  page += R"rawliteral(</b></p>

<div class="fan-wrap">
  <div id="rotor" class="rotor )rawliteral";

  if (msg.relayState)
  {
    page += "spin";
  }

  page += R"rawliteral(">
    <div class="blade b1"></div>
    <div class="blade b2"></div>
    <div class="blade b3"></div>
  </div>
  <div class="hub"></div>
</div>

<a href="/on"><button>ON</button></a>
<a href="/off"><button>OFF</button></a>
<a href="/update"><button>UPDATE</button></a>

</body>
</html>
)rawliteral";

  return page;
}

/* ================= HANDLERS ================= */

void handleRoot()
{
  server.send(200, "text/html", webPage());
}

void handleOn()
{
  msg.relayState = true;
  digitalWrite(RELAY_PIN, HIGH);
  server.send(200, "text/plain", "OK");
}

void handleOff()
{
  msg.relayState = false;
  digitalWrite(RELAY_PIN, LOW);
  server.send(200, "text/plain", "OK");
}

void handleStatus()
{
  server.send(200, "text/plain", msg.relayState ? "1" : "0");
}

/* ================= SETUP ================= */

void setup()
{
  DBG_BEGIN();
  DBG_PRINTLN("\n[BOOT] SLAVE");

  pinMode(RELAY_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);
  digitalWrite(LED_PIN, HIGH);

  // Start Access Point
  WiFi.mode(WIFI_AP);
  WiFi.softAP(apSSID, apPASS);
  DBG_PRINT("[WIFI] AP SSID: ");
  DBG_PRINTLN(apSSID);
  DBG_PRINT("[WIFI] AP PASS: ");
  DBG_PRINTLN(apPASS);
  DBG_PRINT("[WIFI] AP IP: ");
  DBG_PRINTLN(WiFi.softAPIP());
  DBG_PRINT("[WIFI] MAC: ");
  DBG_PRINTLN(WiFi.macAddress());

  // Web routes
  server.on("/", handleRoot);
  server.on("/on", handleOn);
  server.on("/off", handleOff);
  server.on("/status", handleStatus);

  server.begin();
  Serial.println("Web server started");
  ElegantOTA.begin(&server);
  Serial.println("ElegantOTA ready");
  esp_now_init();
  esp_now_set_self_role(ESP_NOW_ROLE_SLAVE);
  esp_now_add_peer(masterMAC, ESP_NOW_ROLE_CONTROLLER, 1, NULL, 0);
  esp_now_register_recv_cb(onReceive);
  esp_now_register_send_cb(onSend);

  // Send initial state once
  sendState();
}

/* ================= LOOP ================= */
void loop()
{
  server.handleClient();

  if (rxFlag)
  {
    blinkReceive();

    DBG_PRINT("[RX] seq=");
    DBG_PRINT(msg.seq);
    DBG_PRINT(" sync=");
    DBG_PRINT(msg.sync);

    if (!msg.sync && msg.seq > last_msg_seq)
    {
      digitalWrite(RELAY_PIN, msg.relayState);
      last_msg_seq = msg.seq;
    }

    if (msg.sync)
    {
      DBG_PRINT("\t\t[TX] seq=");
      DBG_PRINT(msg.seq);
      DBG_PRINT(" sync=");
      DBG_PRINT(msg.sync);
      sendState();
    }

    DBG_PRINTLN("");

    rxFlag = false;
  }

  if (txFlag)
  {
    blinkSend();
    txFlag = false;
  }
  yield();
}
