#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <Adafruit_NeoPixel.h>

#define LED_PIN     5
#define LED_COUNT   100   // 10x10 matrix

// ------------------------
// WiFi Credentials
// ------------------------
const char* ssid = "Philomath-4G";
const char* password = "Philomath@1234";
//
// ------------------------
// Web Server & WebSocket
// ------------------------
WebServer server(80);
WebSocketsServer webSocket(81);

// ------------------------
// LED Matrix Buffer
// ------------------------
Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
byte displayArr[10][10];
uint8_t textR = 255, textG = 0, textB = 0;

// ------------------------
// Brightness
// ------------------------
uint8_t brightnessVal = 10;

// ------------------------
// Scrolling Text State
// ------------------------
String scrollTextStr = "";
int scrollCharIndex = 0;
int scrollColIndex = 0;
bool scrolling = false;
unsigned long lastScrollTime = 0;
int scrollDelay = 120; // ms per column

// ------------------------
// Animation
// ------------------------
String currentAnimation = "scroll";
int animationSpeed = 120;

// ------------------------
// 5×5 Font (A-Z, 0-9)
// ------------------------
const byte fontExt[][5] = {
  {B01110,B10001,B11111,B10001,B10001}, // A
  {B11110,B10001,B11110,B10001,B11110}, // B
  {B01111,B10000,B10000,B10000,B01111}, // C
  {B11110,B10001,B10001,B10001,B11110}, // D
  {B11111,B10000,B11110,B10000,B11111}, // E
  {B11111,B10000,B11110,B10000,B10000}, // F
  {B01111,B10000,B10011,B10001,B01111}, // G
  {B10001,B10001,B11111,B10001,B10001}, // H
  {B01110,B00100,B00100,B00100,B01110}, // I
  {B00111,B00010,B00010,B10010,B01100}, // J
  {B10001,B10010,B11100,B10010,B10001}, // K
  {B10000,B10000,B10000,B10000,B11111}, // L
  {B10001,B11011,B10101,B10001,B10001}, // M
  {B10001,B11001,B10101,B10011,B10001}, // N
  {B01110,B10001,B10001,B10001,B01110}, // O
  {B11110,B10001,B11110,B10000,B10000}, // P
  {B01110,B10001,B10001,B10011,B01111}, // Q
  {B11110,B10001,B11110,B10010,B10001}, // R
  {B01111,B10000,B01110,B00001,B11110}, // S
  {B11111,B00100,B00100,B00100,B00100}, // T
  {B10001,B10001,B10001,B10001,B01110}, // U
  {B10001,B10001,B10001,B01010,B00100}, // V
  {B10001,B10001,B10101,B11011,B10001}, // W
  {B10001,B01010,B00100,B01010,B10001}, // X
  {B10001,B01010,B00100,B00100,B00100}, // Y
  {B11111,B00010,B00100,B01000,B11111}, // Z
  {B01110,B10011,B10101,B11001,B01110}, // 0
  {B00100,B01100,B00100,B00100,B01110}, // 1
  {B01110,B10001,B00010,B00100,B11111}, // 2
  {B11110,B00001,B01110,B00001,B11110}, // 3
  {B00010,B00110,B01010,B11111,B00010}, // 4
  {B11111,B10000,B11110,B00001,B11110}, // 5
  {B01110,B10000,B11110,B10001,B01110}, // 6
  {B11111,B00001,B00010,B00100,B01000}, // 7
  {B01110,B10001,B01110,B10001,B01110}, // 8
  {B01110,B10001,B01111,B00001,B01110}  // 9
};

// ------------------------
// HTML PAGE
// ------------------------
const char webpage[] PROGMEM = R"=====(  
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<title>ESP32 LED Matrix</title>
<style>
body { font-family: 'Segoe UI', sans-serif; background:#fff; color:#333; text-align:center; margin:0; padding:20px; }
h1 { color:#ff4b5c; margin-bottom:20px; }
#controls { display:flex; flex-wrap:wrap; justify-content:center; gap:10px; margin-bottom:20px; }
input[type="color"], input[type="text"], input[type="range"], select { padding:6px; font-size:14px; border-radius:5px; border:1px solid #ccc; outline:none; }
button { padding:8px 12px; font-size:14px; border-radius:5px; border:1px solid #ccc; background:#f25c5c; color:#fff; cursor:pointer; transition:0.2s; }
button:hover { background:#ff7b7b; }
#canvasContainer { width:200px; height:200px; margin:auto; background:#111; display:grid; grid-template-columns:repeat(10,1fr); grid-template-rows:repeat(10,1fr); gap:2px; border-radius:5px; }
.pixel { background:#222; width:100%; height:100%; border-radius:2px; transition:0.1s; }
</style>
</head>
<body>
<h1>LED Matrix</h1>
<div id="status">Connecting...</div>
<div id="controls">
<input type="color" id="colorPicker" value="#ff0000">
<button onclick="clearAll()">Clear</button><br>
<input type="range" id="brightnessSlider" min="10" max="100" value="10"><br>
<label>Animation:</label>
<select id="animationSelect" onchange="changeAnimation()">
<option value="scroll">Scroll Text</option>
<option value="rainbow">Rainbow</option>
<option value="blink">Blink</option>
<option value="sparkle">Random Sparkle</option>
<option value="fire">Fire / Flame</option>

</select><br>
<label>Speed:</label>
<input type="range" id="speedSlider" min="50" max="500" value="120" step="10">
</div>
<div id="canvasContainer"></div>
<input type="text" id="scrollTextInput" placeholder="Scroll Text">
<button onclick="startScrollText()">Start Scroll</button>
<button onclick="stopScroll()">Stop Scroll</button>
<script>
const statusSpan = document.getElementById("status");
const container = document.getElementById("canvasContainer");
const matrixSize = 10;
const pixels = [];
let isDrawing = false;
let lastX = -1, lastY = -1;
let ws = new WebSocket(`ws://${window.location.hostname}:81/`);
ws.onopen = ()=>{statusSpan.textContent="Connected";statusSpan.style.color="lime";}
ws.onclose=()=>{statusSpan.textContent="Disconnected";statusSpan.style.color="red";}
ws.onerror=()=>{statusSpan.textContent="Error";statusSpan.style.color="orange";}
for(let y=0;y<matrixSize;y++){pixels[y]=[];for(let x=0;x<matrixSize;x++){let px=document.createElement("div");px.className="pixel";container.appendChild(px);pixels[y][x]=px;}}
function paintPixel(x,y){if(x<0||x>=matrixSize||y<0||y>=matrixSize)return;if(x===lastX&&y===lastY)return;lastX=x;lastY=y;const px=pixels[y][x];const col=document.getElementById("colorPicker").value;px.style.background=col;const r=parseInt(col.substr(1,2),16);const g=parseInt(col.substr(3,2),16);const b=parseInt(col.substr(5,2),16);const id=(y%2==0)?y*10+x:y*10+(9-x);if(ws.readyState===WebSocket.OPEN)ws.send(`SET:${id}:${r}:${g}:${b}`);}
container.addEventListener("mousedown",e=>{isDrawing=true;const rect=container.getBoundingClientRect();paintPixel(Math.floor((e.clientX-rect.left)/20),Math.floor((e.clientY-rect.top)/20));});
container.addEventListener("mousemove",e=>{if(!isDrawing)return;const rect=container.getBoundingClientRect();paintPixel(Math.floor((e.clientX-rect.left)/20),Math.floor((e.clientY-rect.top)/20));});
document.addEventListener("mouseup",()=>isDrawing=false);
container.addEventListener("touchstart",e=>{e.preventDefault();isDrawing=true;const t=e.touches[0];const rect=container.getBoundingClientRect();paintPixel(Math.floor((t.clientX-rect.left)/20),Math.floor((t.clientY-rect.top)/20));});
container.addEventListener("touchmove",e=>{e.preventDefault();if(!isDrawing)return;const t=e.touches[0];const rect=container.getBoundingClientRect();paintPixel(Math.floor((t.clientX-rect.left)/20),Math.floor((t.clientY-rect.top)/20));});
container.addEventListener("touchend",()=>isDrawing=false);
function clearAll(){if(ws.readyState===WebSocket.OPEN)ws.send("CLEAR");for(let y=0;y<matrixSize;y++)for(let x=0;x<matrixSize;x++)pixels[y][x].style.background="#111";lastX=-1;lastY=-1;}
function stopScroll(){if(ws.readyState===WebSocket.OPEN)ws.send("STOP");}
function startScrollText(){const txt=document.getElementById("scrollTextInput").value.toUpperCase();if(!txt||ws.readyState!==WebSocket.OPEN)return;const col=document.getElementById("colorPicker").value;const r=parseInt(col.substr(1,2),16);const g=parseInt(col.substr(3,2),16);const b=parseInt(col.substr(5,2),16);ws.send(`TEXT:${txt}:${r}:${g}:${b}`);document.getElementById("scrollTextInput").value = "";}
const brightnessSlider=document.getElementById("brightnessSlider");
brightnessSlider.addEventListener("input",()=>{if(ws.readyState===WebSocket.OPEN)ws.send(`BRIGHTNESS:${brightnessSlider.value}`);});
const speedSlider=document.getElementById("speedSlider");
let currentAnimation="scroll";
function changeAnimation(){currentAnimation=document.getElementById("animationSelect").value;if(ws.readyState===WebSocket.OPEN)ws.send(`ANIMATION:${currentAnimation}`);}
speedSlider.addEventListener("input",()=>{if(ws.readyState===WebSocket.OPEN)ws.send(`SPEED:${speedSlider.value}`);});
</script>
</body>
</html>
)=====";

// ------------------------
// Utility Functions
// ------------------------
int getPixelIndex(int r, int c){return (r%2==0)?r*10+c:r*10+(9-c);}
void showDisplay(){for(int r=0;r<10;r++)for(int c=0;c<10;c++){uint32_t col=displayArr[r][c]?strip.Color(textR,textG,textB):0;strip.setPixelColor(getPixelIndex(r,c),col);}strip.show();}
void clearStrip(){memset(displayArr,0,sizeof(displayArr));strip.clear();strip.show();}
void startScroll(String txt){scrollTextStr=txt;scrollCharIndex=0;scrollColIndex=0;scrolling=true;clearStrip();}
void stopScroll(){scrolling=false;clearStrip();}

// ------------------------
// Scroll Logic
// ------------------------
void scrollLoop(){
  if(!scrolling||millis()-lastScrollTime<scrollDelay)return;
  lastScrollTime=millis();
  for(int r=0;r<10;r++)for(int c=0;c<9;c++)displayArr[r][c]=displayArr[r][c+1];
  char c=scrollTextStr[scrollCharIndex];
  const byte* letter=nullptr;
  if(c>='A'&&c<='Z') letter=fontExt[c-'A'];
  else if(c>='0'&&c<='9') letter=fontExt[26+c-'0'];
  for(int r=0;r<10;r++) displayArr[r][9]=0;
  if(letter && scrollColIndex<5) for(int r=0;r<5;r++) displayArr[r+2][9]=(letter[r]>>(4-scrollColIndex))&1;
  showDisplay();
  scrollColIndex++;
  if(scrollColIndex>=7){scrollColIndex=0;scrollCharIndex=(scrollCharIndex+1)%scrollTextStr.length();}
}
void randomSparkle(int count = 5) {
    // Clear previous sparkle slowly
    for (int i = 0; i < LED_COUNT; i++) {
        uint32_t current = strip.getPixelColor(i);
        uint8_t r = (current >> 16) & 0xFF;
        uint8_t g = (current >> 8) & 0xFF;
        uint8_t b = current & 0xFF;
        // Fade each pixel
        r = r > 10 ? r - 10 : 0;
        g = g > 10 ? g - 10 : 0;
        b = b > 10 ? b - 10 : 0;
        strip.setPixelColor(i, strip.Color(r, g, b));
    }

    // Light up random pixels
    for (int i = 0; i < count; i++) {
        int idx = random(LED_COUNT);
        uint8_t r = random(256);
        uint8_t g = random(256);
        uint8_t b = random(256);
        strip.setPixelColor(idx, strip.Color(r, g, b));
    }
    strip.show();
}

// ------------------------
// Animation Loop
// ------------------------
void animationLoop() {
    if (currentAnimation == "scroll") scrollLoop();
    else if (currentAnimation == "rainbow") { /* existing rainbow code */ }
    else if (currentAnimation == "blink") { /* existing blink code */ }
    else if (currentAnimation == "sparkle") randomSparkle();
    else if (currentAnimation == "fire") fireEffect();
}
void fireEffect() {
    static uint8_t heat[10][10] = {0};

    // Step 1: Cool down every cell a little
    for (int r = 0; r < 10; r++) {
        for (int c = 0; c < 10; c++) {
            int cooldown = random(0, 30);
            if (heat[r][c] > cooldown) heat[r][c] -= cooldown;
            else heat[r][c] = 0;
        }
    }

    // Step 2: Heat from bottom rises
    for (int r = 9; r > 0; r--) {
        for (int c = 0; c < 10; c++) {
            heat[r][c] = (heat[r-1][c] + heat[r][c] + heat[r][(c+1)%10] + heat[r][(c+9)%10]) / 4;
        }
    }

    // Step 3: Random sparks at bottom row
    for (int c = 0; c < 10; c++) {
        if (random(255) < 50) heat[0][c] = random(160, 255);
    }

    // Step 4: Map heat to colors and display
    for (int r = 0; r < 10; r++) {
        for (int c = 0; c < 10; c++) {
            uint8_t t = heat[r][c];
            uint8_t rCol = min(255, t * 2);
            uint8_t gCol = min(255, t / 2);
            uint8_t bCol = 0;
            strip.setPixelColor(getPixelIndex(r, c), strip.Color(rCol, gCol, bCol));
        }
    }
    strip.show();
    delay(animationSpeed);
}


// ------------------------
// WebSocket Handler
// ------------------------
void handleWS(String msg){
  Serial.println("[WS] "+msg);
  if(msg=="CLEAR"){ clearStrip(); return; }
  if(msg=="STOP"){ stopScroll(); return; }
  if(msg.startsWith("SET:")){
    int p1=msg.indexOf(':'), p2=msg.indexOf(':',p1+1), p3=msg.indexOf(':',p2+1), p4=msg.indexOf(':',p3+1);
    int px=msg.substring(p1+1,p2).toInt();
    int r=msg.substring(p2+1,p3).toInt();
    int g=msg.substring(p3+1,p4).toInt();
    int b=msg.substring(p4+1).toInt();
    strip.setPixelColor(px, strip.Color(r,g,b));
    strip.show();
    return;
  }
  if(msg.startsWith("TEXT:")){
    int c1=msg.indexOf(':'), c2=msg.indexOf(':',c1+1), c3=msg.indexOf(':',c2+1), c4=msg.indexOf(':',c3+1);
    String txt=msg.substring(c1+1,c2);
    textR=msg.substring(c2+1,c3).toInt();
    textG=msg.substring(c3+1,c4).toInt();
    textB=msg.substring(c4+1).toInt();
    startScroll(txt);
    return;
  }
  if(msg.startsWith("BRIGHTNESS:")){
    int val=msg.substring(msg.indexOf(':')+1).toInt();
    val=constrain(val,10,100);
    brightnessVal=val;
    strip.setBrightness(val);
    strip.show();
  }
  if(msg.startsWith("ANIMATION:")){
    currentAnimation=msg.substring(msg.indexOf(':')+1);
    stopScroll();
    clearStrip();
  }
  if(msg.startsWith("SPEED:")){
    animationSpeed=msg.substring(msg.indexOf(':')+1).toInt();
    animationSpeed=constrain(animationSpeed,50,500);
    scrollDelay=animationSpeed;
  }
}

void wsEvent(uint8_t num,WStype_t type,uint8_t* payload,size_t len){
  if(type==WStype_CONNECTED) Serial.printf("[WS] Client %u connected\n", num);
  else if(type==WStype_DISCONNECTED) Serial.printf("[WS] Client %u disconnected\n", num);
  else if(type==WStype_TEXT) handleWS((char*)payload);
}

// ------------------------
// Setup + Loop
// ------------------------
void setup(){
  Serial.begin(115200);
  strip.begin();
  strip.setBrightness(brightnessVal);
  strip.show();
  Serial.println("Configuring Static IP...");
  IPAddress local_IP(192,168,1,50), gateway(192,168,1,1), subnet(255,255,255,0), primaryDNS(8,8,8,8), secondaryDNS(8,8,4,4);
  if(!WiFi.config(local_IP,gateway,subnet,primaryDNS,secondaryDNS)) Serial.println("⚠️ Static IP Failed");
  Serial.println("Connecting WiFi...");
  WiFi.begin(ssid,password);
  while(WiFi.status()!=WL_CONNECTED){delay(300); Serial.print(".");}
  Serial.print("\nConnected! IP = "); Serial.println(WiFi.localIP());

  server.on("/",[](){server.send_P(200,"text/html",webpage);});
  server.begin();
  webSocket.begin();
  webSocket.onEvent(wsEvent);
}

void loop(){
  webSocket.loop();
  server.handleClient();
  animationLoop();
}
