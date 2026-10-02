#include "LocalWebControl.h"

#include <ESP8266WiFi.h>

namespace {
constexpr char WIFI_PASSWORD[] = "Scoreboard24";
constexpr uint8_t WIFI_CHANNEL = 1;

const char PAGE_HTML[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
  <meta name="theme-color" content="#f4f0e6">
  <title>Pickleball Scoreboard</title>
  <style>
    :root{color-scheme:light;--ink:#192720;--paper:#f4f0e6;--court:#176b52;--lime:#c9e86b;--line:#c8cec2;--muted:#637166;--white:#fffdf7}
    *{box-sizing:border-box}body{margin:0;background:var(--paper);color:var(--ink);font-family:Georgia,"Times New Roman",serif;min-height:100vh}
    header{background:var(--court);color:var(--white);padding:24px max(20px,calc((100vw - 720px)/2));border-bottom:5px solid var(--lime)}
    .eyebrow{font:700 11px/1.2 Arial,sans-serif;letter-spacing:1.5px;text-transform:uppercase;color:var(--lime)}h1{font-size:clamp(27px,7vw,42px);line-height:1.05;margin:8px 0 0;font-weight:600}
    main{max-width:720px;margin:auto;padding:24px 18px 40px}.scoreline{display:grid;grid-template-columns:1fr auto 1fr;align-items:center;gap:12px;border-bottom:1px solid var(--line);padding:4px 0 22px;text-align:center}
    .team{font:700 11px Arial,sans-serif;text-transform:uppercase;letter-spacing:1px;color:var(--muted)}.score{font-size:clamp(64px,18vw,104px);line-height:1;margin-top:5px;font-variant-numeric:tabular-nums}.separator{font-size:36px;color:#9aa497;padding-bottom:4px}
    .modebar{display:flex;justify-content:space-between;align-items:center;padding:17px 0 12px;font:13px Arial,sans-serif;color:var(--muted)}#mode{font-weight:700;color:var(--court)}
    .mode-button{border:1px solid var(--court);border-radius:4px;background:transparent;color:var(--court);padding:9px 12px;font-weight:700;font-size:12px}
    .controls{display:grid;grid-template-columns:1fr 1fr;gap:10px}.control{min-height:90px;background:var(--white);border:1px solid var(--line);border-radius:4px;color:var(--ink);text-align:left;padding:13px 14px;touch-action:none;user-select:none;cursor:pointer;transition:background .12s,border-color .12s,transform .12s}
    .control:active,.control.pressed{background:var(--lime);border-color:var(--court);transform:translateY(1px)}.control strong{display:block;font:700 15px Arial,sans-serif}.control span{display:block;margin-top:7px;color:var(--muted);font:12px/1.35 Arial,sans-serif}
    .sets{display:flex;justify-content:center;gap:22px;padding:18px 0;color:var(--muted);font:12px Arial,sans-serif}.sets b{font-size:15px;color:var(--ink);margin-left:5px}
    footer{border-top:1px solid var(--line);margin-top:10px;padding-top:13px;color:var(--muted);font:12px/1.4 Arial,sans-serif;text-align:center}
    @media(max-width:380px){main{padding-inline:13px}.control{padding:11px;min-height:86px}.control strong{font-size:14px}.sets{gap:14px}}
  </style>
</head>
<body>
  <header><div class="eyebrow">Local scoreboard control</div><h1>Pickleball Scoreboard</h1></header>
  <main>
    <section class="scoreline" aria-label="Current score">
      <div><div class="team">Side A</div><div class="score" id="score-a">0</div></div>
      <div class="separator">:</div>
      <div><div class="team">Side B</div><div class="score" id="score-b">0</div></div>
    </section>
    <div class="modebar"><span>Mode: <span id="mode">Pickleball</span></span><button class="mode-button" id="mode-button" type="button">Switch mode</button></div>
    <section class="controls" aria-label="Score buttons">
      <button class="control" data-button="0"><strong>Side A score</strong><span>Tap +1 · hold to subtract · 3 sec to reset</span></button>
      <button class="control" data-button="1"><strong>Side B score</strong><span>Tap +1 · hold to subtract · 3 sec to reset</span></button>
      <button class="control" data-button="2"><strong>Side A set</strong><span>Advance set score</span></button>
      <button class="control" data-button="3"><strong>Side B set</strong><span>Advance set score</span></button>
    </section>
    <div class="sets"><span>Set A <b id="set-a">OFF</b></span><span>Set B <b id="set-b">OFF</b></span></div>
    <footer>Score updates are shared with the physical display and paired remote.</footer>
  </main>
  <script>
    const buttons=document.querySelectorAll('[data-button]');
    async function press(button,pressType){
      const body=new URLSearchParams({button:String(button),press:String(pressType)});
      try{await fetch('/api/press',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body});}catch(_error){}
    }
    buttons.forEach((button)=>{
      let started=0;
      button.addEventListener('pointerdown',(event)=>{event.preventDefault();started=Date.now();button.classList.add('pressed');button.setPointerCapture(event.pointerId);});
      const release=()=>{if(!started)return;const held=Date.now()-started;started=0;button.classList.remove('pressed');press(button.dataset.button,held<500?1:(held<=3000?2:3));};
      button.addEventListener('pointerup',release);button.addEventListener('pointercancel',release);button.addEventListener('contextmenu',(event)=>event.preventDefault());
    });
    document.getElementById('mode-button').addEventListener('click',()=>press(4,1));
    function showSet(value){return value>=10?'OFF':String(value);}
    async function refresh(){
      try{const response=await fetch('/api/state',{cache:'no-store'});const state=await response.json();
        document.getElementById('score-a').textContent=state.scoreA;document.getElementById('score-b').textContent=state.scoreB;
        document.getElementById('set-a').textContent=showSet(state.setScoreA);document.getElementById('set-b').textContent=showSet(state.setScoreB);
        document.getElementById('mode').textContent=state.universal?'Universal':'Pickleball';
      }catch(_error){}
    }
    refresh();setInterval(refresh,700);
  </script>
</body>
</html>
)HTML";
}

LocalWebControl::LocalWebControl()
    : server_(80),
      queueHead_(0),
      queueTail_(0),
      scoreA_(0),
      scoreB_(0),
      setScoreA_(10),
      setScoreB_(10),
      universalMode_(false) {}

void LocalWebControl::begin() {
  WiFi.mode(WIFI_AP_STA);
  String mac = WiFi.softAPmacAddress();
  mac.replace(":", "");
  const String ssid = String("Pickleball Scoreboard ") + mac.substring(mac.length() - 4);
  WiFi.softAP(ssid.c_str(), WIFI_PASSWORD, WIFI_CHANNEL);

  dnsServer_.start(53, "*", WiFi.softAPIP());
  server_.on("/", HTTP_GET, [this]() { server_.send_P(200, "text/html", PAGE_HTML); });
  server_.on("/generate_204", HTTP_GET, [this]() { server_.send_P(200, "text/html", PAGE_HTML); });
  server_.on("/hotspot-detect.html", HTTP_GET, [this]() { server_.send_P(200, "text/html", PAGE_HTML); });
  server_.on("/connecttest.txt", HTTP_GET, [this]() { server_.send_P(200, "text/html", PAGE_HTML); });
  server_.on("/ncsi.txt", HTTP_GET, [this]() { server_.send_P(200, "text/html", PAGE_HTML); });
  server_.on("/api/state", HTTP_GET, [this]() { sendState(); });
  server_.on("/api/press", HTTP_POST, [this]() {
    if (!server_.hasArg("button") || !server_.hasArg("press")) {
      server_.send(400, "text/plain", "Missing button or press");
      return;
    }

    const int button = server_.arg("button").toInt();
    const int press = server_.arg("press").toInt();
    if (button < 0 || button > 4 || press < 1 || press > 3) {
      server_.send(400, "text/plain", "Invalid button or press");
      return;
    }

    enqueueCommand(static_cast<uint8_t>(button), static_cast<PressType>(press));
    server_.send(202, "text/plain", "Accepted");
  });
  server_.onNotFound([this]() { server_.send_P(200, "text/html", PAGE_HTML); });
  server_.begin();
}

void LocalWebControl::update() {
  dnsServer_.processNextRequest();
  server_.handleClient();
}

void LocalWebControl::enqueueCommand(uint8_t button, PressType press) {
  const uint8_t nextHead = (queueHead_ + 1) % QUEUE_CAPACITY;
  if (nextHead == queueTail_) {
    return;
  }

  commandQueue_[queueHead_].button = button;
  commandQueue_[queueHead_].press = press;
  queueHead_ = nextHead;
}

bool LocalWebControl::poll(RemoteCommand& command) {
  if (queueTail_ == queueHead_) {
    return false;
  }

  command = commandQueue_[queueTail_];
  queueTail_ = (queueTail_ + 1) % QUEUE_CAPACITY;
  return true;
}

void LocalWebControl::setScoreState(uint8_t scoreA, uint8_t scoreB,
                                    uint8_t setScoreA, uint8_t setScoreB,
                                    bool universalMode) {
  scoreA_ = scoreA;
  scoreB_ = scoreB;
  setScoreA_ = setScoreA;
  setScoreB_ = setScoreB;
  universalMode_ = universalMode;
}

void LocalWebControl::sendState() {
  String state = "{\"scoreA\":";
  state += scoreA_;
  state += ",\"scoreB\":";
  state += scoreB_;
  state += ",\"setScoreA\":";
  state += setScoreA_;
  state += ",\"setScoreB\":";
  state += setScoreB_;
  state += ",\"universal\":";
  state += universalMode_ ? "true" : "false";
  state += "}";
  server_.send(200, "application/json", state);
}