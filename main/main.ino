#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <SPI.h>
#include <MFRC522.h>

// WiFi details
const char* ssid = "uofrGuest";
const char* password = "";

// RFID pins
#define SS_PIN 5
#define RST_PIN 22
#define LED_PIN 2

MFRC522 mfrc522(SS_PIN, RST_PIN);
AsyncWebServer server(80);

// Get RFID UID
String gettagid() {
  if (!mfrc522.PICC_IsNewCardPresent()) return "";
  if (!mfrc522.PICC_ReadCardSerial()) return "";

  String content = "";
  for (byte i = 0; i < mfrc522.uid.size; i++) {
    content.concat(String(mfrc522.uid.uidByte[i] < 0x10 ? " 0" : " "));
    content.concat(String(mfrc522.uid.uidByte[i], HEX));
  }
  content.toUpperCase();
  return content.substring(1);
}

// Web page
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML><html>
<head>
<title>RFID Whack-a-Mole</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
  html {font-family: Arial; text-align: center;}
  body {max-width: 600px; margin:0 auto; padding: 20px; background: white; transition: background 0.3s;}
  h1 {font-size: 2.5rem; margin-bottom: 20px;}
  #score {font-size: 3rem; margin: 20px;}
  #uid {font-size: 1rem; margin: 10px;}
  button {padding: 15px 30px; font-size: 1.5rem; margin: 20px; cursor: pointer;}
</style>
</head>
<body>
<h1>RFID Tap-a-Color</h1>
<div id="screen">
  <p>Scan each card to learn its color.</p>
  <p id="uid">UID will show here.</p>
  <button onclick="startGame()">Start Game</button>
</div>

<script>
  let redCard = "54 F0 F6 04";
  let greenCard = "7C DE F9 04";
  let blueCard = "BB 2E F6 04";

  let gameActive = false;
  let score = 0;
  let currentColor = null;
  let roundTime = 3000;
  let timer = null;
  let last_uid = "NONE";
  let waitingForCard = true;

  async function pollUID() {
    const res = await fetch('/uid');
    const uid = await res.text();

    const uidDisplay = document.getElementById('uid');
    if (uidDisplay) uidDisplay.innerText = (uid === "NONE") ? "Waiting..." : uid;

    if (!gameActive) {
      // Show card color reference even on Game Over
      if (uid === redCard) document.body.style.background = "red";
      else if (uid === greenCard) document.body.style.background = "green";
      else if (uid === blueCard) document.body.style.background = "blue";
      else document.body.style.background = "white";
    }

    if (gameActive && waitingForCard && uid !== "NONE" && uid !== last_uid) {
      checkCard(uid);
    }

    last_uid = uid;
  }

  setInterval(pollUID, 100);

  function startGame() {
    gameActive = true;
    score = 0;
    roundTime = 3000;
    document.getElementById('screen').innerHTML = '<div id="score">0</div>';
    nextRound();
  }

  function nextRound() {
    const colors = ["red","green","blue"];
    currentColor = colors[Math.floor(Math.random()*colors.length)];
    document.body.style.background = currentColor;
    clearTimeout(timer);
    timer = setTimeout(gameOver, roundTime);
  }

  function checkCard(uid) {
    if (
      (currentColor==="red" && uid===redCard) ||
      (currentColor==="green" && uid===greenCard) ||
      (currentColor==="blue" && uid===blueCard)
    ) {
      waitingForCard = false;
      clearTimeout(timer);
      score++;
      document.getElementById('score').innerText = score;
      roundTime = Math.max(2000, roundTime-200);
      setTimeout(() => {
        waitingForCard = true;
        nextRound();
      }, 500);
    }
  }

  function gameOver() {
    gameActive = false;
    clearTimeout(timer);
    document.body.style.background = "white";
    document.getElementById('screen').innerHTML = `
      <h2>Game Over!</h2>
      <p>Your score: ${score}</p>
      <p>Scan cards to see their colors.</p>
      <button onclick="startGame()">Play Again</button>
    `;
  }
</script>
</body>
</html>
)rawliteral";

void setup() {
  Serial.begin(115200);
  SPI.begin();
  mfrc522.PCD_Init();

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  WiFi.begin(ssid,password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Connecting...");
  }
  Serial.println("Connected: " + WiFi.localIP().toString());

  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send_P(200,"text/html",index_html);
  });

  server.on("/uid", HTTP_GET, [](AsyncWebServerRequest *request){
    String uid = gettagid();
    if(uid=="") uid=gettagid();
    if(uid==""){
      uid="NONE";
      digitalWrite(LED_PIN, LOW);
    } else digitalWrite(LED_PIN, HIGH);
    request->send(200,"text/plain",uid);
  });

  server.begin();
}

void loop(){}
