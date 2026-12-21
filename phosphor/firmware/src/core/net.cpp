// Wi-Fi setup portal, mDNS name, NTP time and the HTTP API.
//
//   GET  /         control page (send text or an image from any browser)
//   GET  /status   JSON status
//   GET  /screen   what is on screen now, local pages too, in the board's format (RGB565)
//   POST /text     text=..., title=..., ttl=seconds
//   POST /image    multipart file in the board's frame format (RGB565 640x172), ttl=seconds
//   POST /clock    back to the clock page
//   POST /page     name=clock|radio|weather|timer|aquarium|...: show that page
//   POST /cmd      name=..., arg=...: board commands (radio, vol, alarm, timer, state)
//   GET  /settings      settings page for boards that have one (city, language, radio list...)
//   GET  /api/settings  the settings as text, one key=value per line
//   POST /api/settings  the same text in the body (needs header X-Phosphor: 1); saved and applied at once
//   POST /beep     f=Hz, ms=duration, vol=0-100: test tone on the speaker
//   POST /update   multipart firmware .bin            (X-Token header)
//   POST /assets   multipart asset pack (build/assets.bin), restarts (X-Token header)
//   POST /name     name=phosphor-desk, restarts          (X-Token header)
//   POST /wifi-reset  forget Wi-Fi, restarts to setup (X-Token header)

#include <WiFi.h>
#include <WiFiManager.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <Update.h>
#include <Preferences.h>
#include <esp_mac.h>
#include <esp_wifi.h>
#include "net.h"
#include "Board.h"
#include "Assets.h"
#include "Audio.h"
#include "Improv.h"
#include "Watchdog.h"
#include "state.h"
#include "UpdateCheck.h"
#ifdef BOARD_TOUCH349
#include "../boards/touch349/gadget/Motion.h"
#endif
#if __has_include("../../secrets.h")
#include "../../secrets.h"
#endif
#ifndef OTA_TOKEN
#define OTA_TOKEN ""  // no secrets.h: OTA and the admin endpoints stay disabled
#endif

#define TZ_ISTANBUL "<+03>-3"
#define TIME_RESYNC_MS (6UL * 3600 * 1000)
#define WIFI_RETRY_MS 30000

static WebServer server(80);
static Preferences prefs;
static bool services_started = false;
static uint32_t time_synced_ms = 0;
static uint32_t last_retry_ms = 0;

static bool ota_authorized = false;
static bool assets_ok = false;  // the asset pack upload so far
static uint8_t *upload_buf = nullptr;
static size_t upload_len = 0;
static bool upload_overflow = false;

static String macSuffix()
{
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  char text[8];
  snprintf(text, sizeof(text), "%02x%02x", mac[4], mac[5]);
  return text;
}

static String defaultName()
{
  return "phosphor-" + macSuffix();
}

static String apName()
{
  String suffix = macSuffix();
  suffix.toUpperCase();
  return "Phosphor-Setup-" + suffix;
}

// Lowercase a-z, 0-9 and '-' only, as mDNS names need.
static String sanitizeName(String raw)
{
  raw.trim();
  raw.toLowerCase();
  String out;
  for (size_t i = 0; i < raw.length() && out.length() < 31; i++) {
    char c = raw[i];
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
      out += c;
    } else if ((c == '-' || c == '_' || c == ' ') && out.length() && !out.endsWith("-")) {
      out += '-';
    }
  }
  while (out.endsWith("-")) {
    out.remove(out.length() - 1);
  }
  return out.length() ? out : defaultName();
}

static bool authorized()
{
  return strlen(OTA_TOKEN) > 0 && server.header("X-Token") == OTA_TOKEN;
}

static void setTimeout()
{
  uint32_t ttl = server.arg("ttl").toInt();
  state.mode_until_ms = ttl ? millis() + ttl * 1000 : 0;
}

static const char CONTROL_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Phosphor</title>
<style>
body{font:16px/1.5 -apple-system,system-ui,sans-serif;max-width:460px;margin:24px auto;padding:0 16px;color:#1d1c1a;background:#f4f2ec}
h1{font-size:20px;margin:0 0 4px}small{color:#6b6860}
section{background:#fff;border:1px solid #dedbd2;border-radius:10px;padding:14px;margin:16px 0}
textarea,input[type=text]{width:100%;box-sizing:border-box;font:inherit;padding:8px;border:1px solid #cfccc2;border-radius:6px}
button{font:inherit;padding:8px 14px;border:0;border-radius:6px;background:#1d1c1a;color:#fff;margin-top:8px;cursor:pointer}
#msg{min-height:1.5em;color:#6b6860}
a{color:#1d1c1a}
</style></head><body>
<h1 id="name">Phosphor</h1><small id="info"></small>
<section><b>Send text</b>
<input type="text" id="title" placeholder="Title (optional)" style="margin-top:8px">
<textarea id="text" rows="4" placeholder="What should the screen say?" style="margin-top:8px"></textarea>
<button onclick="sendText()">Send</button> <button onclick="post('/clock')">Back to clock</button></section>
<section><b>Settings</b><br><small>City, language, clock, timers, radio stations, pages</small><br><a href="/settings">Open the settings page</a></section>
<div id="msg"></div>
<script>
const $=id=>document.getElementById(id);
function say(t){$('msg').textContent=t}
async function post(url,body){const r=await fetch(url,{method:'POST',body});say(r.ok?'Sent':'Error: '+await r.text())}
function sendText(){const p=new URLSearchParams({text:$('text').value,title:$('title').value});post('/text',p)}
fetch('/status').then(r=>r.json()).then(s=>{$('name').textContent=s.name+'.local';
$('info').textContent=`${s.ip} · ${s.temp_c.toFixed(1)}° · ${Math.round(s.humidity)}% humidity · firmware ${s.fw}`});
</script></body></html>)HTML";

static void sendStatus()
{
  char json[960];
  static const char *MODE_NAMES[] = { "clock", "info", "message", "image", "aquarium", "aquarium-night", "radio", "weather", "timer", "snow", "fire", "sea", "study", "wave", "lava", "hourglass", "settings", "tools", "play", "app", "move" };
  const char *mode = MODE_NAMES[(int)state.mode];
  uint32_t uh0, uh1;
  UpdateCheck_Heap(uh0, uh1);
  char knock[64] = "";
#ifdef BOARD_TOUCH349
  // knock diagnostics: knocks since boot, and the biggest jump off the baseline (g) in the last ~4 s
  snprintf(knock, sizeof(knock), ",\"knock_n\":%lu,\"knock_peak\":%.3f", (unsigned long)Motion_KnockCount(), Motion_KnockPeak());
#endif
  snprintf(json, sizeof(json),
           "{\"name\":\"%s\",\"fw\":\"%s\",\"ip\":\"%s\",\"rssi\":%d,\"mode\":\"%s\","
           "\"temp_c\":%.2f,\"humidity\":%.1f,\"battery_v\":%.2f,\"uptime_s\":%lu,"
           "\"heap_free\":%u,\"psram_free\":%u,\"update\":\"%s\",\"update_heap\":[%u,%u],\"update_code\":%d,"
           "\"model\":\"%s\",\"width\":%d,\"height\":%d,\"format\":\"%s\",\"speaker\":%s,\"volume\":%d,\"inverted\":%s,\"display\":%d,\"brightness\":%d,\"dim\":%d,\"reset\":\"%s\",\"board_rev\":\"%s\"%s}",
           state.name.c_str(), FW_VERSION, Net_Ip().c_str(), Net_Rssi(), mode,
           isnan(state.temp_c) ? 0.0 : state.temp_c, isnan(state.humi) ? 0.0 : state.humi, state.batt_v,
           (unsigned long)(millis() / 1000), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram(), UpdateCheck_Newer(), (unsigned)uh0, (unsigned)uh1, UpdateCheck_Code(),
           board().model(), board().width(), board().height(), board().frameFormat(),
           Audio_Ready() ? "true" : "false", Audio_Volume(), state.inverted ? "true" : "false", board().displayOn(), board().brightness(), board().dimLevel(),
           Watchdog_ResetReason(), board().boardRevision(), knock);
  server.send(200, "application/json", json);
}

static void restartSoon(const char *reply)
{
  server.send(200, "text/plain", reply);
  delay(300);
  ESP.restart();
}

static void setupRoutes()
{
  static const char *header_keys[] = { "X-Token", "X-Phosphor" };
  server.collectHeaders(header_keys, 2);

  server.on("/", HTTP_GET, []() {
    server.send_P(200, "text/html; charset=utf-8", CONTROL_PAGE);
  });

  server.on("/status", HTTP_GET, sendStatus);

  server.on("/screen", HTTP_GET, []() {
    const uint8_t *buf = state.mode == Mode::Image ? state.image : nullptr;
    static uint8_t *shot = nullptr;
    if (!buf) {
      if (!shot) {
        shot = (uint8_t *)ps_malloc(board().frameBytes());
      }
      if (shot && board().snapshot(shot)) {
        buf = shot;
      }
    }
    if (!buf) {
      server.send(404, "text/plain", "local page on screen, no frame\n");
      return;
    }
    server.setContentLength(board().frameBytes());
    server.send(200, "application/octet-stream", "");
    server.sendContent((const char *)buf, board().frameBytes());
  });

  server.on("/text", HTTP_POST, []() {
    String text = server.hasArg("text") ? server.arg("text") : server.arg("plain");
    text.trim();
    if (!text.length()) {
      server.send(400, "text/plain", "text missing\n");
      return;
    }
    state.message = text;
    state.message_title = server.arg("title");
    setTimeout();
    state.mode = Mode::Message;
    state.dirty = true;
    server.send(200, "text/plain", "OK\n");
  });

  server.on(
    "/image", HTTP_POST,
    []() {
      bool ok = !upload_overflow && upload_buf && state.image && board().acceptFrame(upload_buf, upload_len, state.image);
      if (!ok) {
        server.send(400, "text/plain", "not a frame for this board\n");
        return;
      }
      setTimeout();
      state.mode = Mode::Image;
      state.dirty = true;
      server.send(200, "text/plain", "OK\n");
    },
    []() {
      HTTPUpload &up = server.upload();
      const size_t cap = board().frameBytes() + 512;
      if (up.status == UPLOAD_FILE_START) {
        if (!upload_buf) {
          upload_buf = (uint8_t *)ps_malloc(cap);
        }
        upload_len = 0;
        upload_overflow = false;
      } else if (up.status == UPLOAD_FILE_WRITE && upload_buf) {
        if (upload_len + up.currentSize > cap) {
          upload_overflow = true;
        } else {
          memcpy(upload_buf + upload_len, up.buf, up.currentSize);
          upload_len += up.currentSize;
        }
      }
    });

  // Backlight: POST /brightness?pct=5..100; GET reads it. Boards without a backlight answer 501.
  server.on("/brightness", HTTP_ANY, []() {
    if (board().brightness() < 0) {
      server.send(501, "text/plain", "no backlight\n");
      return;
    }
    if (server.hasArg("pct")) {
      board().setBrightness(server.arg("pct").toInt());
    }
    server.send(200, "text/plain", String(board().brightness()) + "\n");
  });

  // Screen off/on (the board keeps running): POST /display?on=0|1; GET reads it. 501 where the board cannot.
  server.on("/display", HTTP_ANY, []() {
    if (board().displayOn() < 0) {
      server.send(501, "text/plain", "no display control\n");
      return;
    }
    if (server.hasArg("on")) {
      board().setDisplayOn(server.arg("on").toInt() != 0);
    }
    server.send(200, "text/plain", String(board().displayOn()) + "\n");
  });

  server.on("/beep", HTTP_POST, []() {
    if (!Audio_Ready()) {
      server.send(501, "text/plain", "no speaker\n");
      return;
    }
    if (server.hasArg("vol")) {
      Audio_SetVolume(server.arg("vol").toInt());
    }
    Audio_Beep(server.hasArg("f") ? server.arg("f").toInt() : 880, server.hasArg("ms") ? server.arg("ms").toInt() : 300);
    server.send(200, "text/plain", "OK\n");
  });

  // Any page by name (see MODE_NAMES); the board's own pages included.
  server.on("/page", HTTP_POST, []() {
    static const char *NAMES[] = { "clock", "info", "message", "image", "aquarium", "aquarium-night", "radio", "weather", "timer", "snow", "fire", "sea", "study", "wave", "lava", "hourglass", "settings", "tools", "play", "app", "move" };
    String name = server.arg("name");
    for (int i = 0; i < (int)(sizeof(NAMES) / sizeof(NAMES[0])); i++) {
      if (name == NAMES[i]) {
        state.mode = (Mode)i;
        state.mode_until_ms = 0;
        state.dirty = true;
        server.send(200, "text/plain", "OK\n");
        return;
      }
    }
    server.send(400, "text/plain", "unknown page\n");
  });

  // Board commands (the bar gadget: radio, vol, alarm, timer); the board answers with JSON or an error line.
  server.on("/settings", HTTP_GET, []() {
    const char *page = board().settingsPage();
    if (!page) {
      server.send(404, "text/plain", "no settings on this board\n");
      return;
    }
    server.send_P(200, "text/html; charset=utf-8", page);
  });

  server.on("/api/settings", HTTP_GET, []() {
    server.send(200, "text/plain; charset=utf-8", board().settingsText());
  });

  server.on("/api/settings", HTTP_POST, []() {
    // A custom header cannot be sent cross-site without a CORS preflight (which this server never approves), so a web
    // page on some other site cannot rewrite the settings through the visitor's browser.
    if (!server.hasHeader("X-Phosphor")) {
      server.send(403, "text/plain", "missing X-Phosphor header\n");
      return;
    }
    String err;
    if (board().applySettings(server.arg("plain"), err)) {
      state.dirty = true;
      server.send(200, "text/plain; charset=utf-8", "OK\n");
    } else {
      server.send(400, "text/plain; charset=utf-8", (err.length() ? err : String("not supported")) + "\n");
    }
  });

  server.on("/cmd", HTTP_POST, []() {
    String reply = board().command(server.arg("name"), server.arg("arg"));
    if (reply.length()) {
      server.send(200, "application/json", reply + "\n");
    } else {
      server.send(400, "text/plain", "unknown command\n");
    }
  });

  server.on("/clock", HTTP_POST, []() {
    state.mode = state.home;
    state.mode_until_ms = 0;
    state.dirty = true;
    server.send(200, "text/plain", "OK\n");
  });

  server.on(
    "/update", HTTP_POST,
    []() {
      if (!ota_authorized) {
        server.send(401, "text/plain", "unauthorized\n");
        return;
      }
      if (Update.hasError()) {
        server.send(500, "text/plain", String(Update.errorString()) + "\n");
        state.dirty = true;
        return;
      }
      restartSoon("OK, restarting\n");
    },
    []() {
      HTTPUpload &up = server.upload();
      if (up.status == UPLOAD_FILE_START) {
        ota_authorized = authorized();
        if (ota_authorized) {
          board().showNotice("Updating", "Installing new firmware...");
          Update.begin(UPDATE_SIZE_UNKNOWN);
        }
      } else if (up.status == UPLOAD_FILE_WRITE && ota_authorized) {
        Watchdog_Feed();  // a firmware upload keeps loop() inside the handler for many seconds
        Update.write(up.buf, up.currentSize);
      } else if (up.status == UPLOAD_FILE_END && ota_authorized) {
        Update.end(true);
      }
    });

  server.on(
    "/assets", HTTP_POST,
    []() {
      if (!ota_authorized) {
        server.send(401, "text/plain", "unauthorized\n");
        return;
      }
      if (!assets_ok) {
        server.send(500, "text/plain", "asset pack not written (no assets partition, or the pack is invalid)\n");
        state.dirty = true;
        return;
      }
      restartSoon("OK, restarting\n");
    },
    []() {
      HTTPUpload &up = server.upload();
      if (up.status == UPLOAD_FILE_START) {
        ota_authorized = authorized();
        assets_ok = false;
        if (ota_authorized) {
          board().showNotice("Updating", "Installing pictures...");
          assets_ok = assets::writeBegin();
        }
      } else if (up.status == UPLOAD_FILE_WRITE && ota_authorized) {
        Watchdog_Feed();
        if (assets_ok) assets_ok = assets::write(up.buf, up.currentSize);
      } else if (up.status == UPLOAD_FILE_END && ota_authorized) {
        assets_ok = assets_ok && assets::writeEnd();
      }
    });

  server.on("/name", HTTP_POST, []() {
    if (!authorized()) {
      server.send(401, "text/plain", "unauthorized\n");
      return;
    }
    String name = sanitizeName(server.arg("name"));
    prefs.putString("name", name);
    restartSoon(("OK, new name " + name + ".local, restarting\n").c_str());
  });

  server.on("/wifi-reset", HTTP_POST, []() {
    if (!authorized()) {
      server.send(401, "text/plain", "unauthorized\n");
      return;
    }
    server.send(200, "text/plain", "OK, opening setup portal\n");
    delay(300);
    Net_ResetWifi();
  });

  server.onNotFound([]() {
    server.send(404, "text/plain", "not found\n");
  });
}

static void startServices()
{
  MDNS.begin(state.name.c_str());
  MDNS.addService("http", "tcp", 80);
  MDNS.addServiceTxt("http", "tcp", "device", "phosphor");
  configTzTime(prefs.getString("tz", TZ_ISTANBUL).c_str(), "pool.ntp.org", "time.google.com");
  setupRoutes();
  server.begin();
  services_started = true;
  Serial.printf("Online: http://%s.local  (%s)\n", state.name.c_str(), Net_Ip().c_str());
}

// Copies NTP time into the RTC so the clock stays right offline.
static void syncTime()
{
  if (time_synced_ms && millis() - time_synced_ms < TIME_RESYNC_MS) {
    return;
  }
  struct tm t;
  if (!getLocalTime(&t, 0) || t.tm_year < 124) {
    return;
  }
  board().setTime({ t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec });
  time_synced_ms = millis() | 1;
  Serial.printf("RTC synced from NTP: %02d:%02d:%02d\n", t.tm_hour, t.tm_min, t.tm_sec);
}

// ---------------------------------------------------------------------------------------------------------------------
// Setup portal: first boot or after a Wi-Fi reset. Non-blocking: Net_Loop() serves it, the gadget stays usable.
// ---------------------------------------------------------------------------------------------------------------------

static WiFiManager *portal = nullptr;
static WiFiManagerParameter *portal_name = nullptr;
static bool portal_active = false;
static bool setup_shown = false;  // the setup screen stays on the panel until tapped away or the portal closes

// The network the WiFi driver has stored (the one WiFi.begin() joins and the setup portal saves to).
static bool savedWifi(String &ssid, String &pass)
{
  wifi_config_t conf;
  memset(&conf, 0, sizeof(conf));
  ssid = "";
  pass = "";
  if (esp_wifi_get_config(WIFI_IF_STA, &conf) != ESP_OK) {
    return false;
  }
  char key[33] = { 0 }, secret[65] = { 0 };
  memcpy(key, conf.sta.ssid, sizeof(conf.sta.ssid));
  memcpy(secret, conf.sta.password, sizeof(conf.sta.password));
  ssid = key;
  pass = secret;
  return ssid.length() > 0;
}

static void startPortal(bool reset)
{
  if (portal_active || portal) {
    return;
  }
  if (reset) {
    WiFiManager wm;
    wm.resetSettings();
  }
  portal = new WiFiManager();
  portal_name = new WiFiManagerParameter("name", "Device name (e.g. desk)", state.name.c_str(), 31);
  portal->addParameter(portal_name);
  portal->setTitle("Setup");
  portal->setHostname(state.name.c_str());
  portal->setConnectTimeout(20);
  portal->setConfigPortalTimeout(0);  // no saved network: stay open until someone sets it up
  portal->setConfigPortalBlocking(false);
  portal->setAPCallback([](WiFiManager *) {
    setup_shown = true;
    board().showSetup(apName().c_str());
  });
  portal_active = true;
  portal->startConfigPortal(apName().c_str());
  Serial.printf("setup portal: %s\n", apName().c_str());
}

// The portal closed: the phone saved a network (we are on it), or it was stopped after a join from the board.
static void finishPortal()
{
  bool connected = Net_Connected();
  portal_active = false;
  if (setup_shown) {
    setup_shown = false;
    state.dirty = true;
  }
  if (!connected) {
    Serial.println("setup portal closed, not configured");
    return;
  }
  String name = sanitizeName(portal_name ? portal_name->getValue() : state.name);
  if (name != state.name) {
    prefs.putString("name", name);
    board().showNotice("Saved", (name + ".local").c_str());
    delay(1500);
    ESP.restart();
  }
  startServices();
}

bool Net_PortalActive()
{
  return portal_active;
}

String Net_PortalName()
{
  return apName();
}

bool Net_SetupShowing()
{
  return portal_active && setup_shown;
}

void Net_DismissSetup()
{
  if (setup_shown) {
    setup_shown = false;
    state.dirty = true;
  }
}

void Net_SetupDraw()
{
  if (Net_SetupShowing()) {
    board().showSetup(apName().c_str());
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Settings > WI-FI: async scan, remembered passwords, joining
// ---------------------------------------------------------------------------------------------------------------------

struct ScannedAp {
  char ssid[33];
  int8_t rssi;
  bool open;
};

static constexpr int WIFI_LIST_MAX = 20;
static constexpr uint32_t WIFI_SCAN_TIMEOUT_MS = 12000;
static constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 20000;
static constexpr int WIFI_KNOWN_MAX = 5;  // networks remembered in NVS (namespace "wifis")
static const char *const WIFI_KNOWN_NS = "wifis";

static ScannedAp wifi_aps[WIFI_LIST_MAX];
static int wifi_ap_count = 0;
static int8_t wifi_scan_state = -2;  // -1 scanning, -2 failed / none yet, >= 0 = networks from the last scan
static uint32_t wifi_scan_ms = 0;
static NetWifiState wifi_state = NET_WIFI_IDLE;
static uint32_t wifi_state_ms = 0;
static String wifi_target, wifi_target_pass;
static String wifi_old_ssid, wifi_old_pass;  // what the driver held before the attempt (put back if it fails)

// Entries: n0..n4, each [len ssid][ssid][len pass][pass] as raw bytes, latest last; "cnt" holds the count.
static bool knownRead(int i, String &ssid, String &pass)
{
  Preferences p;
  p.begin(WIFI_KNOWN_NS, true);
  String key = "n" + String(i);
  size_t len = p.getBytesLength(key.c_str());
  uint8_t buf[2 + 32 + 63];
  bool ok = len >= 2 && len <= sizeof(buf) && p.getBytes(key.c_str(), buf, (int)len) == (int)len;
  p.end();
  if (!ok) {
    return false;
  }
  size_t n = buf[0];
  if (n > 32 || 1 + n >= len) {
    return false;
  }
  size_t m = buf[1 + n];
  if (m > 63 || 2 + n + m != len) {
    return false;
  }
  ssid = "";
  pass = "";
  for (size_t k = 0; k < n; k++) ssid += (char)buf[1 + k];
  for (size_t k = 0; k < m; k++) pass += (char)buf[2 + n + k];
  return true;
}

static void knownSave(const String &ssid, const String &pass)
{
  if (!ssid.length()) {
    return;
  }
  Preferences p;
  p.begin(WIFI_KNOWN_NS, false);
  int count = constrain((int)p.getUChar("cnt", 0), 0, WIFI_KNOWN_MAX);
  p.end();
  String ssids[WIFI_KNOWN_MAX], passes[WIFI_KNOWN_MAX];
  int n = 0;
  for (int i = 0; i < count; i++) {
    String a, b;
    if (knownRead(i, a, b) && n < WIFI_KNOWN_MAX) {
      ssids[n] = a;
      passes[n] = b;
      n++;
    }
  }
  int at = -1;
  for (int i = 0; i < n; i++) {
    if (ssids[i] == ssid) {
      at = i;
    }
  }
  if (at >= 0) {  // known already: new password, and move it to the end (most recently used)
    for (int i = at; i < n - 1; i++) {
      ssids[i] = ssids[i + 1];
      passes[i] = passes[i + 1];
    }
    ssids[n - 1] = ssid;
    passes[n - 1] = pass;
  } else if (n < WIFI_KNOWN_MAX) {
    ssids[n] = ssid;
    passes[n] = pass;
    n++;
  } else {  // full: drop the least recently used
    for (int i = 0; i < WIFI_KNOWN_MAX - 1; i++) {
      ssids[i] = ssids[i + 1];
      passes[i] = passes[i + 1];
    }
    ssids[WIFI_KNOWN_MAX - 1] = ssid;
    passes[WIFI_KNOWN_MAX - 1] = pass;
  }
  p.begin(WIFI_KNOWN_NS, false);
  for (int i = 0; i < WIFI_KNOWN_MAX; i++) {
    String key = "n" + String(i);
    if (i >= n) {
      p.remove(key.c_str());
      continue;
    }
    uint8_t buf[2 + 32 + 63];
    size_t sl = min((size_t)ssids[i].length(), (size_t)32), pl = min((size_t)passes[i].length(), (size_t)63);
    buf[0] = (uint8_t)sl;
    memcpy(buf + 1, ssids[i].c_str(), sl);
    buf[1 + sl] = (uint8_t)pl;
    memcpy(buf + 2 + sl, passes[i].c_str(), pl);
    p.putBytes(key.c_str(), buf, 2 + sl + pl);
  }
  p.putUChar("cnt", (uint8_t)n);
  p.end();
}

static bool knownFind(const String &ssid, String &pass)
{
  Preferences p;
  p.begin(WIFI_KNOWN_NS, true);
  int count = constrain((int)p.getUChar("cnt", 0), 0, WIFI_KNOWN_MAX);
  p.end();
  for (int i = 0; i < count; i++) {
    String a, b;
    if (knownRead(i, a, b) && a == ssid) {
      pass = b;
      return true;
    }
  }
  return false;
}

// The password that joins ssid without asking: open network, the network the driver has saved, or one remembered
// here from an earlier tap. False when the keyboard has to ask.
static bool passwordFor(const String &ssid, bool open, String &pass)
{
  pass = "";
  if (open) {
    return true;
  }
  String cur, cur_pass;
  if (savedWifi(cur, cur_pass) && cur == ssid && cur_pass.length()) {
    pass = cur_pass;
    return true;
  }
  return knownFind(ssid, pass);
}

static void collectScan(int found)
{
  int count = 0;
  for (int i = 0; i < found; i++) {
    String name = WiFi.SSID(i);
    if (!name.length()) {
      continue;  // hidden network
    }
    int rssi = WiFi.RSSI(i);
    bool open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
    int at = -1;
    for (int k = 0; k < count; k++) {
      if (name.equals(wifi_aps[k].ssid)) {
        at = k;
        break;
      }
    }
    if (at >= 0) {  // the same name on several access points: keep the strongest
      if (rssi > wifi_aps[at].rssi) {
        wifi_aps[at].rssi = (int8_t)constrain(rssi, -128, 0);
      }
      wifi_aps[at].open = wifi_aps[at].open && open;
      continue;
    }
    if (count >= WIFI_LIST_MAX) {
      continue;
    }
    ScannedAp &ap = wifi_aps[count++];
    snprintf(ap.ssid, sizeof(ap.ssid), "%s", name.c_str());
    ap.rssi = (int8_t)constrain(rssi, -128, 0);
    ap.open = open;
  }
  for (int i = 1; i < count; i++) {  // strongest first
    ScannedAp tmp = wifi_aps[i];
    int j = i;
    while (j > 0 && wifi_aps[j - 1].rssi < tmp.rssi) {
      wifi_aps[j] = wifi_aps[j - 1];
      j--;
    }
    wifi_aps[j] = tmp;
  }
  wifi_ap_count = count;
  wifi_scan_state = (int8_t)min(count, 127);
  Serial.printf("wifi: scan found %d networks\n", count);
}

void Net_WifiScanStart()
{
  if (wifi_state == NET_WIFI_CONNECTING) {
    return;
  }
  if (portal_active && !(WiFi.getMode() & WIFI_STA)) {
    // The setup portal runs AP-only; a scan (or a join) from the board needs the station side back. AP+STA keeps
    // the setup access point up, so the phone can stay on it.
    WiFi.enableSTA(true);
  }
  WiFi.scanDelete();
  wifi_scan_state = -1;
  wifi_scan_ms = millis();
  if (WiFi.scanNetworks(true, false) == WIFI_SCAN_FAILED) {
    wifi_scan_state = -2;
  }
}

int Net_WifiScanState()
{
  return wifi_scan_state;
}

int Net_WifiCount()
{
  return wifi_ap_count;
}

String Net_WifiSsid(int i)
{
  return i >= 0 && i < wifi_ap_count ? String(wifi_aps[i].ssid) : String();
}

int Net_WifiRssi(int i)
{
  return i >= 0 && i < wifi_ap_count ? (int)wifi_aps[i].rssi : -127;
}

bool Net_WifiOpen(int i)
{
  return i >= 0 && i < wifi_ap_count && wifi_aps[i].open;
}

bool Net_WifiIsCurrent(int i)
{
  return i >= 0 && i < wifi_ap_count && Net_Connected() && WiFi.SSID() == wifi_aps[i].ssid;
}

static void wifiConnectNow(const String &ssid, const String &pass)
{
  savedWifi(wifi_old_ssid, wifi_old_pass);
  wifi_target = ssid;
  wifi_target_pass = pass;
  wifi_state = NET_WIFI_CONNECTING;
  wifi_state_ms = millis();
  WiFi.persistent(true);  // the chosen network is what WiFi.begin() joins on the next boot
  if (WiFi.status() == WL_CONNECTED) {
    WiFi.disconnect(false, false);  // a fresh attempt, even for the network we are on
  }
  WiFi.begin(ssid.c_str(), pass.length() ? pass.c_str() : nullptr);
  Serial.printf("wifi: joining %s...\n", ssid.c_str());
  state.dirty = true;
}

bool Net_WifiRemembered(int i)
{
  if (i < 0 || i >= wifi_ap_count) {
    return false;
  }
  String pass;
  return passwordFor(String(wifi_aps[i].ssid), wifi_aps[i].open, pass);
}

bool Net_WifiConnect(int i)
{
  if (i < 0 || i >= wifi_ap_count) {
    return false;
  }
  if (wifi_state == NET_WIFI_CONNECTING && wifi_target == wifi_aps[i].ssid) {
    return true;  // already joining it
  }
  String pass;
  if (!passwordFor(String(wifi_aps[i].ssid), wifi_aps[i].open, pass)) {
    return false;
  }
  wifiConnectNow(String(wifi_aps[i].ssid), pass);
  return true;
}

void Net_WifiConnectPassword(const String &ssid, const String &password)
{
  wifiConnectNow(ssid, password);
}

int Net_WifiConnectState()
{
  return (int)wifi_state;
}

bool Net_WifiConnectingTo(const String &ssid)
{
  return wifi_state == NET_WIFI_CONNECTING && wifi_target == ssid;
}

void Net_WifiClearResult()
{
  if (wifi_state != NET_WIFI_CONNECTING) {
    wifi_state = NET_WIFI_IDLE;
  }
}

bool Net_WifiBusy()
{
  return wifi_scan_state == -1 || wifi_state == NET_WIFI_CONNECTING;
}

void Net_WifiTick()
{
  if (wifi_scan_state == -1) {
    int16_t found = WiFi.scanComplete();
    if (found >= 0) {
      collectScan(found);
      WiFi.scanDelete();
      state.dirty = true;
    } else if (found == WIFI_SCAN_FAILED || millis() - wifi_scan_ms > WIFI_SCAN_TIMEOUT_MS) {
      WiFi.scanDelete();
      wifi_scan_state = -2;
      state.dirty = true;
    }
  }
  if (wifi_state != NET_WIFI_CONNECTING) {
    return;
  }
  uint32_t waited = millis() - wifi_state_ms;
  wl_status_t status = WiFi.status();
  if (status == WL_CONNECTED && WiFi.SSID() == wifi_target) {
    wifi_state = NET_WIFI_CONNECTED;
    knownSave(wifi_target, wifi_target_pass);
    Serial.printf("wifi: joined %s (%s)\n", wifi_target.c_str(), Net_Ip().c_str());
    if (portal_active && portal) {
      portal->stopConfigPortal();
      finishPortal();
    }
    state.dirty = true;
  } else if (waited > WIFI_CONNECT_TIMEOUT_MS || (status == WL_CONNECT_FAILED && waited > 2000) ||
             (status == WL_NO_SSID_AVAIL && waited > 5000)) {
    wifi_state = NET_WIFI_FAILED;
    Serial.printf("wifi: could not join %s (status %d)\n", wifi_target.c_str(), (int)status);
    // Put the previous network back so a typo does not cost the working connection.
    if (wifi_old_ssid.length() && wifi_old_ssid != wifi_target) {
      WiFi.begin(wifi_old_ssid.c_str(), wifi_old_pass.length() ? wifi_old_pass.c_str() : nullptr);
    } else if (!wifi_old_ssid.length()) {
      WiFi.disconnect(false, true);
    }
    state.dirty = true;
  }
}

void Net_Begin(bool force_portal)
{
  prefs.begin("rlcd", false);
  state.name = prefs.getString("name", defaultName());
  state.home = Mode::Clock;
  state.mode = Mode::Clock;
  state.image = (uint8_t *)ps_calloc(1, board().frameBytes());

  WiFi.persistent(true);  // networks chosen on the board are kept for the next boot
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(state.name.c_str());
  WiFi.setAutoReconnect(true);
  // ESP-IDF's world-safe default is country "01", channels 1-11 only, and an unconnected station does not know the
  // router's country. A 2.4 GHz router on channel 12 or 13 would then be missing from the scan list (seen when the
  // board is connected, gone after a Wi-Fi reset, since the country falls back while it is not joined). An ETSI
  // country (1-13) with 802.11d keeps the AP's own country when connected and covers 1-13 for scans otherwise.
  esp_err_t country_err = esp_wifi_set_country_code("DE", true);
  Serial.printf("wifi: country DE (%s)\n", esp_err_to_name(country_err));
  // With the setup SoftAP up, a scan only listens ~30 ms on the "home" channel (its own channel) between the other
  // channels: too short to hear a router that broadcasts on the same channel, so it would be missing from the list
  // after a Wi-Fi reset. Use the driver's maximum (150 ms) there; harmless when the station is connected.
  wifi_scan_default_params_t scan_params;
  if (esp_wifi_get_scan_parameters(&scan_params) == ESP_OK) {
    scan_params.home_chan_dwell_time = 150;
    esp_wifi_set_scan_parameters(&scan_params);
  }

  String ssid, pass;
  if (!force_portal && savedWifi(ssid, pass)) {
    // Join the saved network in the background: no boot screen, no waiting; Net_Loop starts the services when it is up.
    WiFi.begin();
    knownSave(ssid, pass);  // remembered for one-tap joining, even if this network is forgotten later
    Serial.printf("wifi: joining %s in the background\n", ssid.c_str());
  } else {
    // First setup, or Wi-Fi was reset: the phone portal is the way in, and its screen explains it.
    startPortal(force_portal);
  }
  state.dirty = true;
}

void Net_Loop()
{
  Improv_Poll();
  if (portal_active && portal) {
    bool joined = portal->process();
    if (joined || !portal->getConfigPortalActive()) {
      finishPortal();
    } else if (Net_Connected() && !Improv_Busy()) {
      // Joining happened outside the portal's own page (Improv over USB, or a join from the board's list): the portal
      // is done, and its web server must go so the gadget's HTTP API can take port 80.
      portal->stopConfigPortal();
      finishPortal();
    }
  }
  Net_WifiTick();
  if (WiFi.status() == WL_CONNECTED) {
    if (!services_started) {
      startServices();
    }
    syncTime();
  } else if (!portal_active && !Improv_Busy() && !Net_WifiBusy() && millis() - last_retry_ms > WIFI_RETRY_MS) {
    last_retry_ms = millis();
    WiFi.begin();  // retries the saved network
  }
  if (services_started) {
    server.handleClient();
  }
}

bool Net_Connected()
{
  return WiFi.status() == WL_CONNECTED;
}

String Net_Ip()
{
  return WiFi.localIP().toString();
}

int Net_Rssi()
{
  return WiFi.RSSI();
}

void Net_ResetWifi()
{
  // Forgets the network the driver holds (the board stops joining it and opens the setup portal); the networks
  // remembered in "wifis" stay, so one tap in Settings > WI-FI joins a known one again.
  WiFiManager wm;
  wm.resetSettings();
  ESP.restart();
}

void Net_SetTimezone(const char *posix_tz)
{
  if (prefs.getString("tz", "") != posix_tz) prefs.putString("tz", posix_tz);
  setenv("TZ", posix_tz, 1);
  tzset();
  time_synced_ms = 0;  // copy the local time into the RTC again
  Serial.printf("time zone: %s\n", posix_tz);
}
