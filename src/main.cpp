#include <Arduino.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <math.h>

#if __has_include("adxl_dashboard_config.h")
#include "adxl_dashboard_config.h"
#else
#define WIFI_SSID ""
#define WIFI_PASSWORD ""
#define AP_SSID "ADXL335-Dashboard"
#define AP_PASSWORD "adxl335esp32"
#endif

constexpr uint8_t PIN_X = 32;
constexpr uint8_t PIN_Y = 33;
constexpr uint8_t PIN_Z = 34;
constexpr uint32_t SAMPLE_INTERVAL_US = 5000;  // 200 Hz acquisition

struct AxisCalibration {
  float zero;
  float sensitivity;
};

struct SensorState {
  uint16_t rawX = 0, rawY = 0, rawZ = 0;
  float ax = 0, ay = 0, az = 0;
  float roll = 0, pitch = 0, magnitude = 0;
  float sampleRate = 0;
};

WebServer server(80);
Preferences preferences;
AxisCalibration calibration[3] = {{2048, 410}, {2048, 410}, {2048, 410}};
SensorState sensor;
float filteredRaw[3] = {2048, 2048, 2048};
float filterAlpha = 0.18f;
uint32_t lastSampleUs = 0;
uint32_t rateWindowMs = 0;
uint32_t samplesInWindow = 0;

const char DASHBOARD[] PROGMEM = R"HTML(
<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ADXL335 Dashboard</title><style>
:root{color-scheme:dark;--bg:#09111f;--card:#111c2e;--line:#263752;--muted:#8fa6c5;--x:#ff5f6d;--y:#46d39a;--z:#55a8ff;--accent:#f7c65b}
*{box-sizing:border-box}body{margin:0;background:radial-gradient(circle at top,#142641,var(--bg) 46%);font:14px system-ui;color:#eaf2ff}main{max-width:1180px;margin:auto;padding:20px}
header{display:flex;justify-content:space-between;align-items:center;gap:12px}.status{color:var(--muted)}.dot{display:inline-block;width:9px;height:9px;border-radius:50%;background:#f66;margin-right:7px}.dot.ok{background:#46d39a;box-shadow:0 0 10px #46d39a}
.grid{display:grid;grid-template-columns:repeat(4,1fr);gap:12px;margin:18px 0}.card{background:#111c2ee8;border:1px solid var(--line);border-radius:13px;padding:15px;box-shadow:0 10px 30px #0003}.label{color:var(--muted);font-size:12px;text-transform:uppercase;letter-spacing:.08em}.value{font-size:28px;font-weight:650;margin-top:5px}.unit{font-size:13px;color:var(--muted)}
.charts{display:grid;grid-template-columns:1fr 1fr;gap:12px}canvas{width:100%;height:260px;background:#091321;border-radius:9px;margin-top:10px}.controls{display:flex;flex-wrap:wrap;gap:10px;align-items:center;margin-top:12px}button{border:1px solid #365175;background:#182a44;color:#edf5ff;padding:9px 13px;border-radius:8px;cursor:pointer}button:hover{background:#223b60}button.primary{background:#2563a8}input[type=range]{width:180px}.cal{margin-top:12px}.steps{display:flex;flex-wrap:wrap;gap:7px;margin-top:10px}.steps button.done{border-color:#46d39a;color:#46d39a}.notice{color:var(--muted);margin-top:9px;min-height:20px}.raw{font-family:ui-monospace,monospace;color:var(--muted)}
@media(max-width:800px){.grid{grid-template-columns:repeat(2,1fr)}.charts{grid-template-columns:1fr}}@media(max-width:430px){.grid{grid-template-columns:1fr 1fr}.value{font-size:22px}main{padding:12px}}
</style></head><body><main><header><div><h1 style="margin:0">ADXL335 Motion Dashboard</h1><div class="status">ESP32 DevKit V1 · <span id="mode">connecting</span></div></div><div><span id="dot" class="dot"></span><span id="rate">0</span> Hz</div></header>
<section class="grid">
<div class="card"><div class="label">X acceleration</div><div class="value" style="color:var(--x)"><span id="ax">0.000</span> <span class="unit">g</span></div><div class="raw">ADC <span id="rx">0</span></div></div>
<div class="card"><div class="label">Y acceleration</div><div class="value" style="color:var(--y)"><span id="ay">0.000</span> <span class="unit">g</span></div><div class="raw">ADC <span id="ry">0</span></div></div>
<div class="card"><div class="label">Z acceleration</div><div class="value" style="color:var(--z)"><span id="az">0.000</span> <span class="unit">g</span></div><div class="raw">ADC <span id="rz">0</span></div></div>
<div class="card"><div class="label">Magnitude</div><div class="value"><span id="mag">0.000</span> <span class="unit">g</span></div><div class="raw">Total acceleration</div></div>
<div class="card"><div class="label">Roll</div><div class="value"><span id="roll">0.0</span> <span class="unit">°</span></div></div>
<div class="card"><div class="label">Pitch</div><div class="value"><span id="pitch">0.0</span> <span class="unit">°</span></div></div>
<div class="card"><div class="label">Filter strength</div><div class="value"><span id="filterValue">18</span><span class="unit">%</span></div><input id="filter" type="range" min="2" max="100" value="18"></div>
<div class="card"><div class="label">Recording</div><div class="value" id="recordCount">0</div><div class="raw">CSV samples</div></div>
</section>
<section class="charts"><div class="card"><div class="label">Acceleration history</div><canvas id="accel"></canvas></div><div class="card"><div class="label">Orientation history</div><canvas id="angle"></canvas></div></section>
<section class="card cal"><div class="label">Controls & six-position calibration</div><div class="controls"><button id="zero">Quick zero X/Y (keep sensor level)</button><button id="record" class="primary">Start CSV recording</button><button id="download" disabled>Download CSV</button><button id="reset">Reset calibration</button></div>
<p class="notice">For accurate calibration, hold each named axis steady in the indicated direction, then capture it. Complete all six steps in any order.</p><div class="steps" id="steps"></div><div class="notice" id="notice"></div></section>
</main><script>
const ids=['ax','ay','az','rx','ry','rz','mag','roll','pitch','rate'];const el=Object.fromEntries(ids.map(x=>[x,document.getElementById(x)]));
const N=250, history={ax:[],ay:[],az:[],roll:[],pitch:[]};let recording=false,rows=[],busy=false;
const orientations=[['xp','X +1g'],['xn','X -1g'],['yp','Y +1g'],['yn','Y -1g'],['zp','Z +1g'],['zn','Z -1g']];
document.getElementById('steps').innerHTML=orientations.map(([k,n])=>`<button data-pose="${k}">Capture ${n}</button>`).join('');
function push(k,v){history[k].push(v);if(history[k].length>N)history[k].shift()}
function chart(canvas,series,range){const dpr=devicePixelRatio||1,w=canvas.clientWidth,h=canvas.clientHeight;if(canvas.width!==w*dpr||canvas.height!==h*dpr){canvas.width=w*dpr;canvas.height=h*dpr}const c=canvas.getContext('2d');c.setTransform(dpr,0,0,dpr,0,0);c.clearRect(0,0,w,h);c.strokeStyle='#263752';c.lineWidth=1;for(let i=1;i<4;i++){let y=h*i/4;c.beginPath();c.moveTo(0,y);c.lineTo(w,y);c.stroke()}for(const [key,color] of series){const a=history[key];c.strokeStyle=color;c.lineWidth=2;c.beginPath();a.forEach((v,i)=>{const x=i/(N-1)*w,y=h-(v-range[0])/(range[1]-range[0])*h;i?c.lineTo(x,y):c.moveTo(x,y)});c.stroke()}}
async function poll(){if(busy)return;try{const r=await fetch('/api/data',{cache:'no-store'});const d=await r.json();ids.forEach(k=>el[k].textContent=(k[0]==='r'&&k!=='roll'||k==='rate'?Math.round(d[k]):d[k].toFixed(k==='roll'||k==='pitch'?1:3)));['ax','ay','az','roll','pitch'].forEach(k=>push(k,d[k]));chart(document.getElementById('accel'),[['ax','#ff5f6d'],['ay','#46d39a'],['az','#55a8ff']],[-2,2]);chart(document.getElementById('angle'),[['roll','#f7c65b'],['pitch','#bd7bff']],[-180,180]);document.getElementById('dot').className='dot ok';document.getElementById('mode').textContent=d.network;if(recording){rows.push([Date.now(),d.ax,d.ay,d.az,d.roll,d.pitch,d.mag,d.rate]);document.getElementById('recordCount').textContent=rows.length}}catch(e){document.getElementById('dot').className='dot'}}
setInterval(poll,40);poll();
const filter=document.getElementById('filter');filter.oninput=()=>document.getElementById('filterValue').textContent=filter.value;filter.onchange=()=>fetch('/api/filter?alpha='+(filter.value/100),{method:'POST'});
async function action(url,msg){busy=true;document.getElementById('notice').textContent=msg;try{const r=await fetch(url,{method:'POST'}),d=await r.json();document.getElementById('notice').textContent=d.message||'Done';return d}catch(e){document.getElementById('notice').textContent='Request failed'}finally{busy=false}}
document.getElementById('steps').onclick=async e=>{const p=e.target.dataset.pose;if(!p)return;const d=await action('/api/calibrate?pose='+p,'Hold still — collecting 400 samples…');if(d.ok)e.target.classList.add('done')};
document.getElementById('zero').onclick=()=>action('/api/zero','Keep the board level and still — collecting…');document.getElementById('reset').onclick=async()=>{if(confirm('Erase saved calibration?')){await action('/api/reset','Resetting…');document.querySelectorAll('.steps button').forEach(b=>b.classList.remove('done'))}};
document.getElementById('record').onclick=function(){recording=!recording;this.textContent=recording?'Stop recording':'Start CSV recording';document.getElementById('download').disabled=!rows.length};
document.getElementById('download').onclick=()=>{const csv='time_ms,ax_g,ay_g,az_g,roll_deg,pitch_deg,magnitude_g,sample_hz\n'+rows.map(r=>r.join(',')).join('\n');const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([csv],{type:'text/csv'}));a.download='adxl335-'+new Date().toISOString().replace(/[:.]/g,'-')+'.csv';a.click();URL.revokeObjectURL(a.href)};
</script></body></html>)HTML";

void saveCalibration() {
  preferences.begin("adxl335", false);
  preferences.putBytes("cal", calibration, sizeof(calibration));
  preferences.end();
}

void loadCalibration() {
  preferences.begin("adxl335", true);
  if (preferences.getBytesLength("cal") == sizeof(calibration))
    preferences.getBytes("cal", calibration, sizeof(calibration));
  filterAlpha = preferences.getFloat("alpha", 0.18f);
  preferences.end();
}

void resetCalibration() {
  calibration[0] = {2048, 410}; calibration[1] = {2048, 410}; calibration[2] = {2048, 410};
  preferences.begin("adxl335", false); preferences.clear(); preferences.end();
}

void readAveraged(float out[3], uint16_t count = 400) {
  uint32_t sum[3] = {0, 0, 0};
  for (uint16_t i = 0; i < count; ++i) {
    sum[0] += analogRead(PIN_X); sum[1] += analogRead(PIN_Y); sum[2] += analogRead(PIN_Z);
    delayMicroseconds(1000);
  }
  for (uint8_t i = 0; i < 3; ++i) out[i] = float(sum[i]) / count;
}

void updateSensor() {
  uint32_t now = micros();
  if (now - lastSampleUs < SAMPLE_INTERVAL_US) return;
  lastSampleUs = now;
  uint16_t raw[3] = {(uint16_t)analogRead(PIN_X), (uint16_t)analogRead(PIN_Y), (uint16_t)analogRead(PIN_Z)};
  for (uint8_t i = 0; i < 3; ++i) filteredRaw[i] += filterAlpha * (raw[i] - filteredRaw[i]);
  sensor.rawX = raw[0]; sensor.rawY = raw[1]; sensor.rawZ = raw[2];
  sensor.ax = (filteredRaw[0] - calibration[0].zero) / calibration[0].sensitivity;
  sensor.ay = (filteredRaw[1] - calibration[1].zero) / calibration[1].sensitivity;
  sensor.az = (filteredRaw[2] - calibration[2].zero) / calibration[2].sensitivity;
  sensor.roll = atan2f(sensor.ay, sensor.az) * 180.0f / PI;
  sensor.pitch = atan2f(-sensor.ax, sqrtf(sensor.ay * sensor.ay + sensor.az * sensor.az)) * 180.0f / PI;
  sensor.magnitude = sqrtf(sensor.ax * sensor.ax + sensor.ay * sensor.ay + sensor.az * sensor.az);
  ++samplesInWindow;
  uint32_t ms = millis();
  if (ms - rateWindowMs >= 1000) {
    sensor.sampleRate = samplesInWindow * 1000.0f / (ms - rateWindowMs);
    samplesInWindow = 0; rateWindowMs = ms;
  }
}

void jsonMessage(bool ok, const String &message) {
  server.send(200, "application/json", String("{\"ok\":") + (ok ? "true" : "false") + ",\"message\":\"" + message + "\"}");
}

void setupRoutes() {
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", DASHBOARD); });
  server.on("/api/data", HTTP_GET, [] {
    char json[384];
    snprintf(json, sizeof(json), "{\"rx\":%u,\"ry\":%u,\"rz\":%u,\"ax\":%.4f,\"ay\":%.4f,\"az\":%.4f,\"roll\":%.3f,\"pitch\":%.3f,\"mag\":%.4f,\"rate\":%.1f,\"network\":\"%s · %s\"}", sensor.rawX, sensor.rawY, sensor.rawZ, sensor.ax, sensor.ay, sensor.az, sensor.roll, sensor.pitch, sensor.magnitude, sensor.sampleRate, WiFi.getMode() == WIFI_AP ? "Access point" : "Wi-Fi", WiFi.getMode() == WIFI_AP ? WiFi.softAPIP().toString().c_str() : WiFi.localIP().toString().c_str());
    server.send(200, "application/json", json);
  });
  server.on("/api/filter", HTTP_POST, [] {
    float value = constrain(server.arg("alpha").toFloat(), 0.02f, 1.0f); filterAlpha = value;
    preferences.begin("adxl335", false); preferences.putFloat("alpha", value); preferences.end();
    jsonMessage(true, "Filter updated");
  });
  server.on("/api/calibrate", HTTP_POST, [] {
    String pose = server.arg("pose"); int axis = pose.startsWith("x") ? 0 : pose.startsWith("y") ? 1 : pose.startsWith("z") ? 2 : -1;
    if (axis < 0 || (pose[1] != 'p' && pose[1] != 'n')) { server.send(400, "application/json", "{\"ok\":false,\"message\":\"Invalid pose\"}"); return; }
    float avg[3]; readAveraged(avg); preferences.begin("adxl335", false); preferences.putFloat(pose.c_str(), avg[axis]);
    const char *positive[3] = {"xp", "yp", "zp"}; const char *negative[3] = {"xn", "yn", "zn"};
    if (preferences.isKey(positive[axis]) && preferences.isKey(negative[axis])) {
      float p = preferences.getFloat(positive[axis]), n = preferences.getFloat(negative[axis]);
      calibration[axis].zero = (p + n) * 0.5f; calibration[axis].sensitivity = (p - n) * 0.5f;
      if (fabsf(calibration[axis].sensitivity) < 50) { preferences.end(); jsonMessage(false, "Calibration span too small; check orientation and wiring"); return; }
      preferences.putBytes("cal", calibration, sizeof(calibration));
    }
    preferences.end(); jsonMessage(true, "Pose captured; axis calibration is saved after both directions are captured");
  });
  server.on("/api/zero", HTTP_POST, [] {
    float avg[3]; readAveraged(avg); calibration[0].zero = avg[0]; calibration[1].zero = avg[1];
    calibration[2].zero = avg[2] - calibration[2].sensitivity; saveCalibration();
    for (uint8_t i=0;i<3;++i) filteredRaw[i]=avg[i]; jsonMessage(true, "Level zero saved (X=0g, Y=0g, Z=+1g)");
  });
  server.on("/api/reset", HTTP_POST, [] { resetCalibration(); jsonMessage(true, "Calibration reset to nominal defaults"); });
  server.onNotFound([] { server.send(404, "text/plain", "Not found"); });
}

void startNetwork() {
  WiFi.mode(WIFI_STA);
  if (strlen(WIFI_SSID)) { WiFi.begin(WIFI_SSID, WIFI_PASSWORD); Serial.printf("Connecting to %s", WIFI_SSID); }
  uint32_t start = millis();
  while (strlen(WIFI_SSID) && WiFi.status() != WL_CONNECTED && millis() - start < 15000) { delay(300); Serial.print('.'); }
  if (WiFi.status() == WL_CONNECTED) { Serial.printf("\nDashboard: http://%s\n", WiFi.localIP().toString().c_str()); return; }
  WiFi.disconnect(true); WiFi.mode(WIFI_AP); WiFi.softAP(AP_SSID, AP_PASSWORD);
  Serial.printf("\nAP fallback: %s\nPassword: %s\nDashboard: http://%s\n", AP_SSID, AP_PASSWORD, WiFi.softAPIP().toString().c_str());
}

void setup() {
  Serial.begin(115200); delay(300);
  analogReadResolution(12); analogSetPinAttenuation(PIN_X, ADC_11db); analogSetPinAttenuation(PIN_Y, ADC_11db); analogSetPinAttenuation(PIN_Z, ADC_11db);
  loadCalibration(); float initial[3]; readAveraged(initial, 100); for (uint8_t i=0;i<3;++i) filteredRaw[i]=initial[i];
  startNetwork(); setupRoutes(); server.begin(); rateWindowMs = millis(); lastSampleUs = micros();
}

void loop() { updateSensor(); server.handleClient(); delay(1); }

