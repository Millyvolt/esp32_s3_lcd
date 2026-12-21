#ifdef BOARD_TOUCH349

#include "SettingsUi.h"
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <ricmoo_qrcode.h>
#include "ClockFaces.h"
#include "../../../core/net.h"
#include "../../../core/Board.h"
#include "../../../core/state.h"
#include "../../../core/UpdateCheck.h"
#include "Gadget.h"
#include "Settings.h"
#include "Theme.h"
#include "Vfd.h"

using namespace vfd;

// ---------------------------------------------------------------------------------------------------------------------
// Items and texts
// ---------------------------------------------------------------------------------------------------------------------

enum Item : uint8_t { THEME, CLOCK, UNITS, LANG, BRIGHT, CITY, CYCLE, HOLIDAYS, NIGHT, SAVER, PAGES, HELP, WIFI, ABOUT, POWER, ITEM_COUNT };

struct ItemText {
  const char *en, *tr;            // in the list
  const char *what_en, *what_tr;  // above the value
};

static const ItemText ITEMS[ITEM_COUNT] = {
  { "THEME", "TEMA", "LOOK OF EVERY PAGE", "TÜM SAYFALARIN GÖRÜNÜMÜ" },
  { "CLOCK", "SAAT", "CLOCK STYLE", "SAAT BİÇİMİ" },
  { "UNITS", "BİRİM", "TEMPERATURE", "SICAKLIK" },
  { "LANGUAGE", "DİL", "TEXT ON SCREEN", "EKRANDAKİ YAZILAR" },
  { "BRIGHTNESS", "PARLAKLIK", "SCREEN LIGHT", "EKRAN IŞIĞI" },
  { "CITY", "ŞEHİR", "WEATHER AND TIME ZONE", "HAVA DURUMU VE SAAT DİLİMİ" },
  { "AUTO PAGE", "OTO SAYFA", "AMBIENT PAGES TURN BY THEMSELVES", "SAHNELER KENDİLİĞİNDEN DÖNER" },
  { "HOLIDAYS", "YILBAŞI", "WINTER LIGHTS ON THE SNOW PAGE", "KAR SAYFASINDA YILBAŞI IŞIKLARI" },
  { "NIGHT DIM", "GECE KISMA", "SCREEN DIMS AT NIGHT", "EKRAN GECE KISILIR" },
  { "BATTERY", "PİL", "SAVER: LESS LIGHT, SLOWER SCENES", "TASARRUF: AZ IŞIK, YAVAŞ SAHNE" },
  { "PAGES", "SAYFALAR", "TAP THE NAME: SHOW OR HIDE", "İSME DOKUN: GÖSTER YA DA GİZLE" },
  { "HELP", "YARDIM", nullptr, nullptr },
  { "WI-FI", "WI-FI", nullptr, nullptr },
  { "ABOUT", "HAKKINDA", nullptr, nullptr },
  { "POWER OFF", "GÜÇ KAPAT", nullptr, nullptr },
};

// The tutorial, one screen per page of it. Lines fit the panel (33 glyphs at size 2).
struct HelpPage {
  const char *title_en, *title_tr;
  const char *en[4], *tr[4];
};

static const HelpPage HELP_PAGES[] = {
  { "GESTURES", "HAREKETLER",
    { "SWIPE LEFT/RIGHT: NEXT PAGE", "SWIPE UP/DOWN: VOLUME", "TAP OR HOLD THINGS ON SCREEN", "IN AN APP: SWIPE SIDEWAYS = BACK" },
    { "SAĞA/SOLA KAYDIR: SAYFA", "YUKARI/AŞAĞI KAYDIR: SES", "EKRANDAKİLERE DOKUN, BASILI TUT", "UYGULAMADA: YANA KAYDIR = GERİ" } },
  { "CLOCK", "SAAT",
    { "BELL: DAILY, WEEKDAYS, ONCE, OFF", "TAP ALARM HOURS +1, MINUTES +5", "HOLD: ALARM ON/OFF", "RINGING: TAP +10 MIN, HOLD OFF" },
    { "ZİL: HER GÜN/HAFTA İÇİ/TEK/KAPALI", "ALARM SAATİNE DOKUN +1, DAKİKA +5", "BASILI TUT: ALARM AÇ/KAPA", "ÇALARKEN: DOKUN +10 DK, TUT KAPAT" } },
  { "RADIO", "RADYO",
    { "TAP: PLAY / STOP", "GENRE KEY: PLAY, AGAIN: NEXT", "HOLD THE EQUALIZER: NEW LOOK", "HOLD THE DANCERS: CHANGE" },
    { "DOKUN: ÇAL / DURDUR", "TÜR: ÇAL, TEKRAR: SONRAKİ", "EKOLAYZIRA BASILI TUT: DEĞİŞ", "DANSÇILARA BASILI TUT: DEĞİŞ" } },
  { "TIMERS", "SAYAÇLAR",
    { "TAP: START / PAUSE", "HOLD: RESET", "TIMER KEYS: ADD MINUTES", "HOURGLASS: TILT TO POUR" },
    { "DOKUN: BAŞLAT / DURAKLAT", "BASILI TUT: SIFIRLA", "SAYAÇ TUŞLARI: DAKİKA EKLE", "KUM SAATİ: EĞ, KUM AKSIN" } },
  { "MOVE", "HAREKET",
    { "25 MIN SITTING, 5 MIN MOVING", "TAP: START / PAUSE", "HOLD: RESET", "RUNS ON UNDER THE OTHER PAGES" },
    { "25 DK OTUR, 5 DK HAREKET ET", "DOKUN: BAŞLAT / DURAKLAT", "BASILI TUT: SIFIRLA", "BAŞKA SAYFADAYKEN DE ÇALIŞIR" } },
  { "SCENES", "SAHNELER",
    { "FISH TANK: TAP TO FEED", "FIREPLACE: TAP, CAT WAKES", "LIGHTHOUSE: TAP, BIG WAVE", "LAVA LAMP: TAP, NEW COLORS" },
    { "AKVARYUM: DOKUN, YEM AT", "ŞÖMİNE: DOKUN, KEDİ UYANSIN", "FENER: DOKUN, BÜYÜK DALGA", "LAV LAMBASI: DOKUN, YENİ RENK" } },
  { "MORE SCENES", "DAHA FAZLA",
    { "SNOW: TAP OR SHAKE TO STIR", "SNOW: HOLD FOR THE GLOBE", "SHIP: TAP THE WATER", "TILT: WATER AND SAND MOVE" },
    { "KAR: DOKUN YA DA SALLA", "KAR: BASILI TUT, KAR KÜRESİ", "GEMİ: SUYA DOKUN", "EĞ: SU VE KUM AKAR" } },
  { "TOOLS", "ARAÇLAR",
    { "TAP A TILE: OPEN THE APP", "SWIPE LEFT/RIGHT: BACK TO TILES", "LEVEL: TAP SETS ZERO, HOLD CLEARS", "COIN: TAP OR SHAKE TO FLIP" },
    { "KUTUYA DOKUN: UYGULAMA AÇILIR", "SAĞA/SOLA KAYDIR: KUTULARA DÖN", "TERAZİ: DOKUN SIFIR, BASILI SİL", "YAZI-TURA: DOKUN YA DA SALLA" } },
  { "MORE TOOLS", "DAHA FAZLA ARAÇ",
    { "BREATHE: TAP START, HOLD BEEP", "SCORE: TAP +1, HOLD -1", "LAMP: TAP COLOR, UP/DOWN LIGHT", "SETTINGS > PAGES: HIDE PAGES" },
    { "NEFES: DOKUN BAŞLAT, BASILI BİP", "SKOR: DOKUN +1, BASILI TUT -1", "LAMBA: DOKUN RENK, KAYDIR IŞIK", "AYARLAR > SAYFALAR: GİZLE" } },
  { "PLAY", "OYUN",
    { "KEEPER: TAP A LANE, SAVE SHIPS", "TAP LIGHTS THAT LANE AT ONCE", "HOLD: PAUSE. NO SWIPES IN PLAY", "PAUSE/TITLE: SWIPE SIDEWAYS=BACK" },
    { "FENER: ŞERİDE DOKUN, GEMİ KURTAR", "DOKUN: O ŞERİT HEMEN YANAR", "BASILI TUT: DURAKLAT", "DURAK/BAŞLIK: YANA KAYDIR=GERİ" } },
  { "MORE PLAY", "DAHA FAZLA OYUN",
    { "21: 10 HANDS, MOST WINS TAKES IT", "KNOCK ONCE: STAND, TWICE: HIT", "RUNNER: TOP JUMPS, BOTTOM DUCKS", "SWIPE SIDEWAYS: BACK TO TILES" },
    { "21: 10 EL, EN ÇOK KAZANAN ALIR", "1 VURUŞ: DUR, 2 VURUŞ: KART", "KOŞU: ÜST ZIPLAR, ALT EĞİLİR", "YANA KAYDIR: KUTULARA DÖN" } },
  { "BUTTONS", "TUŞLAR",
    { "BOOT: BRIGHTNESS", "HOLD BOOT 5 S: NEW WI-FI", "PWR: SCREEN ON/OFF", "WI-FI VIEW: HOLD = NEW WI-FI" },
    { "BOOT: PARLAKLIK", "BOOT 5 SN BASILI: YENİ WI-FI", "PWR: EKRAN AÇ/KAPA", "WI-FI: BASILI TUT = YENİ AĞ" } },
};
static constexpr int HELP_COUNT = sizeof(HELP_PAGES) / sizeof(HELP_PAGES[0]);

// Cities for the list, west to east, so stepping through them walks the time zones.
struct City {
  const char *name;
  float lat, lon;
};

static const City CITIES[] = {
  { "Honolulu", 21.31f, -157.86f },     { "Anchorage", 61.22f, -149.90f },   { "Vancouver", 49.28f, -123.12f },
  { "San Francisco", 37.77f, -122.42f }, { "Seattle", 47.61f, -122.33f },     { "Los Angeles", 34.05f, -118.24f },
  { "Phoenix", 33.45f, -112.07f },      { "Denver", 39.74f, -104.99f },      { "Mexico City", 19.43f, -99.13f },
  { "Dallas", 32.78f, -96.80f },        { "Houston", 29.76f, -95.37f },      { "Chicago", 41.88f, -87.63f },
  { "Miami", 25.76f, -80.19f },         { "Toronto", 43.65f, -79.38f },      { "Lima", -12.05f, -77.04f },
  { "Bogota", 4.71f, -74.07f },         { "New York", 40.71f, -74.01f },     { "Boston", 42.36f, -71.06f },
  { "Santiago", -33.45f, -70.67f },     { "Buenos Aires", -34.60f, -58.38f }, { "Sao Paulo", -23.55f, -46.63f },
  { "Rio de Janeiro", -22.91f, -43.17f }, { "Reykjavik", 64.15f, -21.94f },  { "Lisbon", 38.72f, -9.14f },
  { "Dublin", 53.35f, -6.26f },         { "Madrid", 40.42f, -3.70f },        { "London", 51.51f, -0.13f },
  { "Paris", 48.86f, 2.35f },           { "Lagos", 6.52f, 3.38f },           { "Brussels", 50.85f, 4.35f },
  { "Amsterdam", 52.37f, 4.90f },       { "Rome", 41.90f, 12.50f },          { "Berlin", 52.52f, 13.40f },
  { "Vienna", 48.21f, 16.37f },         { "Stockholm", 59.33f, 18.07f },     { "Warsaw", 52.23f, 21.01f },
  { "Athens", 37.98f, 23.73f },         { "Helsinki", 60.17f, 24.94f },      { "Johannesburg", -26.20f, 28.05f },
  { "Istanbul", 41.01f, 28.98f },       { "Kyiv", 50.45f, 30.52f },          { "Cairo", 30.04f, 31.24f },
  { "Ankara", 39.93f, 32.86f },         { "Nairobi", -1.29f, 36.82f },       { "Moscow", 55.76f, 37.62f },
  { "Riyadh", 24.71f, 46.68f },         { "Tehran", 35.69f, 51.39f },        { "Dubai", 25.20f, 55.27f },
  { "Karachi", 24.86f, 67.01f },        { "Mumbai", 19.08f, 72.88f },        { "Delhi", 28.61f, 77.21f },
  { "Bangalore", 12.97f, 77.59f },      { "Dhaka", 23.81f, 90.41f },         { "Bangkok", 13.76f, 100.50f },
  { "Singapore", 1.35f, 103.82f },      { "Jakarta", -6.21f, 106.85f },      { "Hong Kong", 22.32f, 114.17f },
  { "Perth", -31.95f, 115.86f },        { "Beijing", 39.90f, 116.41f },      { "Manila", 14.60f, 120.98f },
  { "Shanghai", 31.23f, 121.47f },      { "Taipei", 25.03f, 121.57f },       { "Seoul", 37.57f, 126.98f },
  { "Tokyo", 35.68f, 139.69f },         { "Melbourne", -37.81f, 144.96f },   { "Sydney", -33.87f, 151.21f },
  { "Auckland", -36.85f, 174.76f },
};
static constexpr int CITY_COUNT = sizeof(CITIES) / sizeof(CITIES[0]);

static const uint8_t CYCLES[] = { 0, 1, 5, 15 };  // auto page, minutes

// ---------------------------------------------------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------------------------------------------------

static Preferences prefs;
static bool prefs_open = false;
static int sel = 0;       // selected item
static int help_page = 0;
static int page_sel = 1;  // PAGES item: the page the arrows picked (index in Gadget_Page*, 0 = the clock)
static int cycle_min = -1;  // -1 = not read yet
static int xmas = -1;       // holidays: 0 = by the date, 1 = always, 2 = never; -1 = not read yet

static int city_idx = -1;          // city picked from the list, -1 = the saved one
static uint32_t wifi_confirm_until = 0;  // "hold again to forget Wi-Fi" is waiting for the second hold until then
static uint32_t power_confirm_until = 0;  // "tap again to power off" is waiting for the second tap until then
static uint32_t city_save_at = 0;  // when to save it (stepping stopped), 0 = nothing pending

enum class Look : uint8_t { Idle, Running, Found, Failed };
static volatile Look look = Look::Idle;
static uint32_t look_done_ms = 0;
static bool look_saved = false;
static String look_city;
static float look_lat = 0, look_lon = 0;
static constexpr uint32_t NOTE_MS = 4000;  // "found" / "not found" stays this long

// Wi-Fi item: the scan list, the current connection + QR, or the password keyboard.
enum class WifiView : uint8_t { List, Info, Password };
static WifiView wifi_view = WifiView::List;
static int wifi_sel = 0;            // selected network in the list
static bool wifi_on = false;        // the WI-FI item was on screen last tick
static int wifi_last_state = 0;     // last Net_WifiConnectState() seen, for the outcome banner
static uint32_t wifi_rescan_at = 0;  // next automatic rescan while the list is open
static uint32_t wifi_note_until = 0;
static String wifi_note;            // the line shown in the banner: joining, joined, could not join...
static String wifi_pass_ssid;       // network the keyboard is typing for
static String wifi_pass;            // typed password (kept after a failed attempt, cleared on success / leaving)
static bool wifi_pass_show = false; // tap the password field: show the typed characters instead of dots
static int wifi_plane = 0;          // keyboard: 0 = lower case, 1 = capitals, 2 = digits and symbols
static constexpr uint32_t WIFI_RESCAN_MS = 30000;

static void openPrefs()
{
  if (prefs_open) return;
  prefs.begin("ui", false);
  prefs_open = true;
}

int SettingsUi_CycleMin()
{
  if (cycle_min < 0) {
    openPrefs();
    cycle_min = prefs.getUChar("cycle", 0);
  }
  return cycle_min;
}

static int xmasMode()
{
  if (xmas < 0) {
    openPrefs();
    xmas = prefs.getUChar("xmas", 0);
  }
  return xmas;
}

void SettingsUi_SetHolidays(int mode)
{
  xmas = constrain(mode, 0, 2);
  openPrefs();
  prefs.putUChar("xmas", xmas);
}

bool SettingsUi_Holidays()
{
  int m = xmasMode();
  if (m) return m == 1;
  time_t t = time(nullptr);
  if (t < 1700000000) return false;  // clock not set yet
  struct tm tm;
  localtime_r(&t, &tm);
  return tm.tm_mon == 11 || (tm.tm_mon == 0 && tm.tm_mday <= 6);  // Dec 1 - Jan 6
}

static void apply(const String &lines)
{
  String err;
  if (!settings::apply(lines, err)) Serial.printf("settings: %s\n", err.c_str());
}

// ---------------------------------------------------------------------------------------------------------------------
// Wi-Fi: entering/leaving the item, notes. The list, the keyboard and the joins are further down with the drawing.
// ---------------------------------------------------------------------------------------------------------------------

static bool onWifiItem() { return state.mode == Mode::Settings && sel == WIFI; }

static bool wifiNoteOn() { return wifi_note_until && (int32_t)(wifi_note_until - millis()) > 0; }

static void wifiNote(const char *en, const char *tr, uint32_t ms)
{
  wifi_note = L(en, tr);
  wifi_note_until = millis() + ms;
  state.dirty = true;
}

static void wifiEnter()
{
  wifi_view = WifiView::List;
  wifi_sel = 0;
  wifi_plane = 0;
  wifi_pass = "";
  wifi_pass_ssid = "";
  wifi_pass_show = false;
  wifi_note_until = 0;
  Net_WifiClearResult();
  wifi_last_state = Net_WifiConnectState();
  Net_WifiScanStart();
  wifi_rescan_at = millis() + WIFI_RESCAN_MS;
}

static void wifiLeave()
{
  wifi_view = WifiView::List;
  wifi_plane = 0;
  wifi_pass = "";
  wifi_pass_ssid = "";
  wifi_pass_show = false;
  wifi_note_until = 0;
  Net_WifiClearResult();
}

// ---------------------------------------------------------------------------------------------------------------------
// City: from the list, or found by the IP address (ip-api.com, plain HTTP, no key)
// ---------------------------------------------------------------------------------------------------------------------

static bool jsonText(const String &b, const char *key, String &out)
{
  String k = String("\"") + key + "\":\"";
  int i = b.indexOf(k);
  if (i < 0) return false;
  i += k.length();
  int j = b.indexOf('"', i);
  if (j < 0) return false;
  out = b.substring(i, j);
  return out.length() > 0;
}

static bool jsonNumber(const String &b, const char *key, float &out)
{
  String k = String("\"") + key + "\":";
  int i = b.indexOf(k);
  if (i < 0) return false;
  out = b.substring(i + k.length()).toFloat();
  return true;
}

static void lookupTask(void *)
{
  bool ok = false;
  HTTPClient http;
  http.setTimeout(6000);
  if (http.begin("http://ip-api.com/json/?fields=status,city,lat,lon")) {
    if (http.GET() == 200) {
      String b = http.getString();
      ok = b.indexOf("\"success\"") >= 0 && jsonText(b, "city", look_city) && jsonNumber(b, "lat", look_lat) &&
           jsonNumber(b, "lon", look_lon);
    }
    http.end();
  }
  look_saved = false;
  look_done_ms = millis();
  look = ok ? Look::Found : Look::Failed;
  state.dirty = true;
  vTaskDelete(nullptr);
}

static void startLookup()
{
  if (look == Look::Running) return;
  if (WiFi.status() != WL_CONNECTED) {
    look = Look::Failed;
    look_done_ms = millis();
    return;
  }
  city_save_at = 0;
  city_idx = -1;
  look = Look::Running;
  if (xTaskCreatePinnedToCore(lookupTask, "iplookup", 6144, nullptr, 1, nullptr, 0) != pdPASS) look = Look::Failed;
}

static int nearestCity()
{
  String cur = settings::city();
  for (int i = 0; i < CITY_COUNT; i++) {
    if (cur.equalsIgnoreCase(CITIES[i].name)) return i;
  }
  float lon = settings::lon(), lat = settings::lat(), best = 1e9;
  int bi = 0;
  for (int i = 0; i < CITY_COUNT; i++) {
    float d = fabsf(CITIES[i].lon - lon) + 0.5f * fabsf(CITIES[i].lat - lat);
    if (d < best) best = d, bi = i;
  }
  return bi;
}

static String cityLine(const char *name, float lat, float lon)
{
  return String("city=") + name + "\nlat=" + String(lat, 4) + "\nlon=" + String(lon, 4) + "\n";
}

void SettingsUi_Tick()
{
  if (city_save_at && (int32_t)(millis() - city_save_at) >= 0) {
    city_save_at = 0;
    const City &c = CITIES[city_idx];
    apply(cityLine(c.name, c.lat, c.lon));
    city_idx = -1;
  }
  if (look == Look::Found && !look_saved) {
    look_saved = true;
    apply(cityLine(look_city.c_str(), look_lat, look_lon));
  }

  // Wi-Fi item: start/stop its view with the item, follow the join, rescan now and then.
  bool on = onWifiItem();
  if (on && !wifi_on) wifiEnter();
  else if (!on && wifi_on) wifiLeave();
  wifi_on = on;
  if (wifi_note_until && (int32_t)(millis() - wifi_note_until) >= 0) {
    wifi_note_until = 0;
    state.dirty = true;
  }
  if (on) {
    int cs = Net_WifiConnectState();
    if (cs != wifi_last_state) {
      wifi_last_state = cs;
      if (cs == NET_WIFI_CONNECTED) {
        wifi_pass = "";  // joined: the password is in NVS now
        wifi_pass_ssid = "";
        wifi_pass_show = false;
        wifiNote("CONNECTED", "BAĞLANDI", 3000);
      } else if (cs == NET_WIFI_FAILED) {
        wifiNote("COULD NOT CONNECT", "BAĞLANAMADI", 4000);
      }
    }
    int n = Net_WifiCount();
    if (wifi_sel >= n) wifi_sel = max(0, n - 1);
    if (wifi_view == WifiView::List && wifi_rescan_at && !Net_WifiBusy() && (int32_t)(millis() - wifi_rescan_at) >= 0) {
      wifi_rescan_at = millis() + WIFI_RESCAN_MS;
      Net_WifiScanStart();
    }
  } else {
    wifi_last_state = 0;
  }
}

static bool wifiConfirming() { return wifi_confirm_until && (int32_t)(wifi_confirm_until - millis()) > 0; }
static bool powerConfirming() { return power_confirm_until && (int32_t)(power_confirm_until - millis()) > 0; }

bool SettingsUi_Busy()
{
  return wifiConfirming() || powerConfirming() || look == Look::Running || ((look == Look::Found || look == Look::Failed) && millis() - look_done_ms < NOTE_MS + 200) ||
         wifiNoteOn() || (onWifiItem() && Net_WifiBusy());
}

// ---------------------------------------------------------------------------------------------------------------------
// Changing values
// ---------------------------------------------------------------------------------------------------------------------

static void change(int dir)
{
  switch (sel) {
    case THEME: theme::set((theme::Id)((theme::current() + dir + theme::COUNT) % theme::COUNT)); break;
    case CLOCK: apply(settings::h24() ? "h24=0\n" : "h24=1\n"); break;
    case UNITS: apply(settings::fahrenheit() ? "unit=c\n" : "unit=f\n"); break;
    case LANG: apply(settings::tr() ? "lang=en\n" : "lang=tr\n"); break;
    case BRIGHT: {
      int b = board().brightness();
      if (b < 0) break;
      int to = dir > 0 ? (b / 10 + 1) * 10 : ((b + 9) / 10 - 1) * 10;
      board().setBrightness(constrain(to, 5, 100), false);  // the panel shows the level; no overlay
      break;
    }
    case CITY:
      if (city_idx < 0) city_idx = nearestCity();
      city_idx = (city_idx + dir + CITY_COUNT) % CITY_COUNT;
      city_save_at = millis() + 1500;  // save (and fetch the weather) once the stepping stops
      look = Look::Idle;
      break;
    case CYCLE: {
      int n = sizeof(CYCLES), i = 0;
      while (i < n && CYCLES[i] != SettingsUi_CycleMin()) i++;
      cycle_min = CYCLES[(i + dir + n) % n];
      openPrefs();
      prefs.putUChar("cycle", cycle_min);
      break;
    }
    case HOLIDAYS: SettingsUi_SetHolidays((xmasMode() + dir + 3) % 3); break;
    case NIGHT: apply((String("night=") + (settings::nightMode() + dir + settings::NIGHT_MODES) % settings::NIGHT_MODES + "\n").c_str()); break;
    case SAVER: apply((String("saver=") + ((int)settings::saver() + dir + settings::SAVER_MODES) % settings::SAVER_MODES + "\n").c_str()); break;
    case PAGES: page_sel = (page_sel + dir + Gadget_PageCount()) % Gadget_PageCount(); break;
    case HELP: help_page = (help_page + dir + HELP_COUNT) % HELP_COUNT; break;
    default: return;
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------------------------------------------------

static constexpr int LIST_X = 16, ROW_Y = 19, ROW_H = 30, ROWS = 5;
static constexpr int DIV_X = 206;               // line between list and panel
static constexpr int PX0 = 226, PX1 = 626;      // the panel
static constexpr int ZONE_L = 300, ZONE_R = 552;  // tap zones: back left of this, next right of that
static constexpr int VALUE_Y = 58;

static const char *const ARROW[] = { "...#", "..##", ".###", "####", ".###", "..##", "...#" };

static int listTop() { return constrain(sel - ROWS / 2, 0, ITEM_COUNT - ROWS); }

static void drawList()
{
  int top = listTop();
  for (int r = 0; r < ROWS; r++) {
    int i = top + r, y = ROW_Y + r * ROW_H;
    const char *name = L(ITEMS[i].en, ITEMS[i].tr);
    if (i == sel) {
      sprite(ARROW, 7, LIST_X, y, 2, HOT, true);
      text(name, LIST_X + 18, y, 2, LIT_INK);
    } else {
      text(name, LIST_X + 18, y, 2, DIM_INK);
    }
  }
  // where the window is in the list
  rect(DIV_X, 12, 1, H - 24, GHOST);
  int th = (H - 24) * ROWS / ITEM_COUNT, ty = 12 + (H - 24) * top / ITEM_COUNT;
  rect(DIV_X - 1, ty, 3, th, DIM);
}

// A line of text centered in the panel at the biggest size that fits between the arrows.
static void centered(const char *s, int y, int max_p, const Ink &ink)
{
  int room = ZONE_R - ZONE_L + 40;
  int p = max_p;
  while (p > 2 && textWidth(s, p) > room) p--;
  int w = textWidth(s, p);
  text(s, (PX0 + PX1 - w) / 2, y + (4 - p) * 4, p, ink);
}

// A title and up to four lines; the first line bright when it is the answer (network name, version).
static void drawLines(const char *title, const char *const *lines, int n, bool first_lit, const char *corner = nullptr)
{
  text(title, PX0, 14, 2, HOT_INK);
  if (corner) text(corner, PX1 - textWidth(corner, 2), 14, 2, DIM_INK);
  for (int i = 0; i < n; i++) {
    if (lines[i] && *lines[i]) text(lines[i], PX0, 46 + i * 28, 2, i == 0 && first_lit ? LIT_INK : DIM_INK);
  }
}

static void drawValue()
{
  const ItemText &it = ITEMS[sel];
  text(L(it.what_en, it.what_tr), PX0, 14, 2, DIM_INK);
  sprite(ARROW, 7, PX0, VALUE_Y + 3, 3, HOT);
  sprite(ARROW, 7, PX1 - 12, VALUE_Y + 3, 3, HOT, true);

  String value, note;
  bool note_hot = false;
  switch (sel) {
    case THEME: value = theme::def().name; break;
    case CLOCK: value = settings::h24() ? L("24 HOUR", "24 SAAT") : L("12 HOUR", "12 SAAT"); break;
    case UNITS:
      value = settings::fahrenheit() ? "°F" : "°C";
      note = settings::fahrenheit() ? "FAHRENHEIT" : L("CELSIUS", "SANTİGRAT");
      break;
    case LANG: value = settings::tr() ? "TÜRKÇE" : "ENGLISH"; break;
    case BRIGHT: {
      int b = board().brightness();
      value = b < 0 ? String("-") : String(b) + "%";
      break;
    }
    case CITY:
      value = city_idx >= 0 ? CITIES[city_idx].name : settings::city().c_str();
      if (look == Look::Running) note = L("LOOKING UP...", "ARANIYOR...");
      else if (look == Look::Found && millis() - look_done_ms < NOTE_MS) note = L("FOUND BY YOUR IP", "IP İLE BULUNDU");
      else if (look == Look::Failed && millis() - look_done_ms < NOTE_MS) note = L("NOT FOUND, TRY THE LIST", "BULUNAMADI, LİSTEDEN SEÇ");
      else note = L("TAP THE NAME: FIND ME BY IP", "İSME DOKUN: IP İLE BUL");
      break;
    case CYCLE: {
      int m = SettingsUi_CycleMin();
      value = m ? String(m) + L(" MIN", " DK") : String(L("OFF", "KAPALI"));
      break;
    }
    case PAGES: {
      page_sel = constrain(page_sel, 0, Gadget_PageCount() - 1);
      value = Gadget_PageName(page_sel);
      bool shown = Gadget_PageShown(page_sel);
      note_hot = !shown;
      note = !Gadget_PageCanHide(page_sel) ? L("ALWAYS SHOWN", "HEP GÖRÜNÜR") : shown ? L("SHOWN", "GÖRÜNÜR") : L("HIDDEN", "GİZLİ");
      break;
    }
    case HOLIDAYS: {
      static const char *const EN[] = { "BY DATE", "ALWAYS", "OFF" }, *const TR[] = { "TARİHE GÖRE", "HEP AÇIK", "KAPALI" };
      value = L(EN[xmasMode()], TR[xmasMode()]);
      if (xmasMode() == 0) note = L("DEC 1 - JAN 6", "1 ARALIK - 6 OCAK");
      break;
    }
    case NIGHT: {
      int a, b;
      if (!settings::nightWindow(settings::nightMode(), a, b)) {
        value = L("OFF", "KAPALI");
      } else {
        char w[16];
        snprintf(w, sizeof(w), "%02d:%02d-%02d:%02d", a / 60, a % 60, b / 60, b % 60);
        value = w;
        note = String(L("SCREEN TO ", "EKRAN %")) + settings::NIGHT_DIM_PCT + L("%", "");
      }
      break;
    }
    case SAVER: {
      static const char *const EN[] = { "BELOW 20%", "ON", "OFF" };
      static const char *const TR[] = { "%20 ALTINDA", "AÇIK", "KAPALI" };
      value = L(EN[(int)settings::saver()], TR[(int)settings::saver()]);
      if (settings::saver() == settings::Saver::Low) note = L("UNTIL IT IS CHARGED", "ŞARJ OLANA KADAR");
      break;
    }
    default: break;
  }
  centered(value.c_str(), VALUE_Y, 4, LIT_INK);

  if (sel == BRIGHT && board().brightness() >= 0) {
    int b = board().brightness(), x0 = (PX0 + PX1) / 2 - 119;
    for (int i = 0; i < 20; i++) {
      bool on = b >= (i + 1) * 5;
      rect(x0 + i * 12, 120, 8, 14, on ? LIT : GHOST);
    }
  } else if (note.length()) {
    int w = textWidth(note.c_str(), 2);
    text(note.c_str(), (PX0 + PX1 - w) / 2, 124, 2, look == Look::Running || note_hot ? HOT_INK : sel == PAGES ? LIT_INK : DIM_INK);
  }
}

// A QR code of the text at the right end of the panel: dark modules on a light square even in the dark themes, 5 px per
// module (a phone camera reads that off this panel from arm's length), with a quiet zone of the rest of the 172 px.
static void drawQr(const String &url)
{
  QRCode qr;
  static uint8_t modules[160];
  if (qrcode_getBufferSize(3) > sizeof(modules) || qrcode_initText(&qr, modules, 3, ECC_MEDIUM, url.c_str()) != 0) return;
  const int M = 5, SIDE = 172, X0 = PX1 - SIDE, off = (SIDE - qr.size * M) / 2;
  rect(X0, 0, SIDE, SIDE, 0xFFFF);
  for (int y = 0; y < qr.size; y++) {
    for (int x = 0; x < qr.size; x++) {
      if (qrcode_getModule(&qr, x, y)) rect(X0 + off + x * M, off + y * M, M, M, 0x0000);
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Wi-Fi views: the network list, the current connection with its QR code, and the password keyboard
// ---------------------------------------------------------------------------------------------------------------------

static constexpr int WIFI_ROW_Y = 40, WIFI_ROW_H = 30, WIFI_ROWS = 4;
static constexpr int WIFI_SSID_X = PX0 + 42;
static constexpr int WIFI_SSID_W = PX1 - WIFI_SSID_X - 60;  // room left before the one-tap mark and the signal bars

static const char *const LOCK[] = { "..###..", ".#...#.", ".#...#.", "#######", "##...##", "##...##", "#######" };
// Beside a network whose password the board knows (open, saved, or remembered): it joins on a single tap.
static const char *const CHECK[] = { "....#", "...#.", "#.#..", ".#...", "....." };

// Key glyphs the pixel fonts do not all carry (the C64/Amiga fonts have no '@', '&' or '^', the VFD font no '$' or
// ';'), drawn as sprites so the keyboard looks the same in every theme.
static const char *const G_AT[] = { ".###.", "#...#", "#.###", "#.#.#", "#.###", "#....", ".####" };
static const char *const G_DOLLAR[] = { "..#..", ".####", "#.#..", ".###.", "..#.#", "####.", "..#.." };
static const char *const G_CARET[] = { "..#..", ".#.#.", "#...#", ".....", ".....", ".....", "....." };
static const char *const G_AMP[] = { ".##..", "#..#.", "#.#..", ".#...", "#.#.#", "#..#.", ".##.#" };
static const char *const G_SEMI[] = { ".....", "..#..", "..#..", ".....", "..#..", "..#..", ".#..." };

static const char *const *keyGlyph(char c)
{
  switch (c) {
    case '@': return G_AT;
    case '$': return G_DOLLAR;
    case '^': return G_CARET;
    case '&': return G_AMP;
    case ';': return G_SEMI;
    default: return nullptr;
  }
}

// Cuts s down to max_w pixels at pitch p, ending in "..".
static String fitText(const String &s, int max_w, int p)
{
  if (textWidth(s.c_str(), p) <= max_w) {
    return s;
  }
  String out = s;
  while (out.length() > 1 && textWidth((out + "..").c_str(), p) > max_w) {
    out.remove(out.length() - 1);
  }
  return out + "..";
}

// Three bars by signal strength, a dim outline for the ones it does not reach.
static void drawBars(int x, int bottom, int rssi, uint16_t color)
{
  int bars = rssi > -60 ? 3 : rssi > -72 ? 2 : 1;
  for (int i = 0; i < 3; i++) {
    int h = 8 + i * 5, bx = x + i * 9;
    if (i < bars) rect(bx, bottom - h, 6, h, color);
    else frame(bx, bottom - h, 6, h, GHOST);
  }
}

static int wifiTop()
{
  return constrain(wifi_sel - WIFI_ROWS / 2, 0, max(0, Net_WifiCount() - WIFI_ROWS));
}

// Header: title on the left, what the radio is doing on the right. Below: the networks, strongest first. The header
// opens the current connection (IP and QR code for the settings page); tap a row to join; swipe up/down to walk
// the list; an empty spot scans again.
static void drawWifiList()
{
  const int n = Net_WifiCount();
  const int scan = Net_WifiScanState();
  text("WI-FI", PX0, 12, 2, HOT_INK);

  String corner;
  const Ink *ink = &DIM_INK;
  if (Net_WifiConnectState() == NET_WIFI_CONNECTING) {
    corner = L("CONNECTING...", "BAĞLANIYOR...");
    ink = &HOT_INK;
  } else if (scan == -1) {
    corner = L("SCANNING...", "ARANIYOR...");
    ink = &HOT_INK;
  } else if (Net_Connected()) {
    corner = fitText(WiFi.SSID(), PX1 - PX0 - textWidth("WI-FI", 2) - 16, 2);
    ink = &LIT_INK;
  } else if (Net_PortalActive()) {
    corner = L("SETUP MODE", "KURULUM MODU");
  } else if (scan == -2) {
    corner = L("SCAN FAILED", "ARAMA BAŞARISIZ");
  } else {
    corner = L("NOT CONNECTED", "BAĞLI DEĞİL");
  }
  text(corner.c_str(), PX1 - textWidth(corner.c_str(), 2), 12, 2, *ink);

  if (n == 0) {
    const char *line = scan == -1 ? L("SCANNING...", "ARANIYOR...") : L("NO NETWORKS", "AĞ BULUNAMADI");
    text(line, (PX0 + PX1 - textWidth(line, 2)) / 2, 76, 2, DIM_INK);
    if (scan != -1) {
      const char *hint = L("TAP: SCAN AGAIN", "DOKUN: YENİDEN ARA");
      text(hint, (PX0 + PX1 - textWidth(hint, 2)) / 2, 112, 2, DIM_INK);
    }
    return;
  }

  int top = wifiTop();
  for (int r = 0; r < WIFI_ROWS && top + r < n; r++) {
    int i = top + r, y = WIFI_ROW_Y + r * WIFI_ROW_H;
    bool chosen = i == wifi_sel, cur = Net_WifiIsCurrent(i), joining = Net_WifiConnectingTo(Net_WifiSsid(i));
    if (chosen) sprite(ARROW, 7, PX0, y + 2, 2, HOT, true);
    if (!Net_WifiOpen(i)) sprite(LOCK, 7, PX0 + 20, y + 3, 2, chosen ? HOT : cur ? LIT : DIM);
    String name = fitText(Net_WifiSsid(i), WIFI_SSID_W, 2);
    text(name.c_str(), WIFI_SSID_X, y + 2, 2, chosen || cur ? LIT_INK : DIM_INK);
    if (Net_WifiRemembered(i)) sprite(CHECK, 5, PX1 - 48, y + 4, 2, chosen ? HOT : LIT);
    drawBars(PX1 - 32, y + 22, Net_WifiRssi(i), cur || joining ? HOT : chosen ? LIT : DIM);
  }
  if (n > WIFI_ROWS) {  // where the window is in the list
    rect(PX1 + 8, 12, 1, H - 24, GHOST);
    int th = (H - 24) * WIFI_ROWS / n, ty = 12 + (H - 24) * top / n;
    rect(PX1 + 7, ty, 3, th, DIM);
  }
}

// The current connection as before: SSID, IP, signal and the QR code that opens the settings page on a phone.
static void drawWifiInfo()
{
  String l[4];
  bool up = WiFi.status() == WL_CONNECTED;
  if (up) l[0] = WiFi.SSID();
  else if (Net_PortalActive()) l[0] = Net_PortalName();
  else l[0] = L("NOT CONNECTED", "BAĞLI DEĞİL");
  if (up && l[0].length() > 17) l[0] = l[0].substring(0, 17);  // the QR code takes the right side
  l[1] = up ? WiFi.localIP().toString() : String();
  l[2] = up ? String(L("SIGNAL ", "SİNYAL ")) + WiFi.RSSI() + " DBM" : String();
  l[3] = L("HOLD: NEW WI-FI", "TUT: YENİ WI-FI");
  const char *p[4] = { l[0].c_str(), l[1].c_str(), l[2].c_str(), l[3].c_str() };
  drawLines(up ? L("SCAN FOR SETTINGS", "AYARLAR İÇİN OKUT") : L("NETWORK", "AĞ"), p, 4, true, L("TAP: LIST", "DOKUN: LİSTE"));
  if (up) drawQr("http://" + l[1] + "/settings");  // the IP: Android often cannot resolve .local
}

// ---- password keyboard (full screen) -----------------------------------------------------------------------------

static constexpr int KB_FIELD_X = 12, KB_FIELD_Y = 20, KB_FIELD_H = 24;
static constexpr int KB_ROW_Y = 48, KB_ROW_H = 26, KB_ROW_GAP = 3, KB_KEY_W = 58, KB_KEY_GAP = 4;
static constexpr int KB_CTRL_Y = 136, KB_CTRL_H = 26, KB_CTRL_GAP = 6;
static constexpr int KB_MIN_PASS = 8, KB_MAX_PASS = 63;  // WPA passphrase lengths

// All three planes use the glyphs every theme font has (plus the sprites above), so no key shows up as '?'.
static const char *const KB_ROWS[3][3] = {
  { "qwertyuiop", "asdfghjkl", "zxcvbnm" },
  { "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" },
  { "1234567890", "!@#$%^&*()", "-_=+.,?:;/" },
};

enum KbCtrl : uint8_t { KB_SHIFT, KB_PLANE, KB_SPACE, KB_DEL, KB_CANCEL, KB_OK };

struct KbKeyDef {
  uint8_t ctrl;
  const char *en, *tr;
  int w;
};

static const KbKeyDef KB_CTRL[] = {
  { KB_SHIFT, "SHIFT", "SHIFT", 78 },
  { KB_PLANE, "?123", "?123", 78 },
  { KB_SPACE, "SPACE", "BOŞLUK", 92 },
  { KB_DEL, "DEL", "SİL", 76 },
  { KB_CANCEL, "CANCEL", "İPTAL", 104 },
  { KB_OK, "CONNECT", "BAĞLAN", 104 },
};
static constexpr int KB_CTRL_COUNT = sizeof(KB_CTRL) / sizeof(KB_CTRL[0]);

static int kbCtrlWidth()
{
  int w = 0;
  for (int i = 0; i < KB_CTRL_COUNT; i++) {
    w += KB_CTRL[i].w + (i ? KB_CTRL_GAP : 0);
  }
  return w;
}

static void drawKey(int x, int y, int w, int h, const char *label, bool hot, bool enabled = true)
{
  rect(x, y, w, h, GHOST);
  frame(x, y, w, h, hot ? HOT : DIM);
  const char *const *g = (label[0] && !label[1]) ? keyGlyph(label[0]) : nullptr;
  if (g) {
    sprite(g, 7, x + (w - 10) / 2, y + (h - 14) / 2, 2, !enabled ? DIM : hot ? HOT : LIT);
  } else {
    int tw = textWidth(label, 2);
    text(label, x + (w - tw) / 2, y + (h - 14) / 2, 2, !enabled ? DIM_INK : hot ? HOT_INK : LIT_INK);
  }
}

static void drawKeyboard()
{
  const char *title = L("WI-FI PASSWORD", "WI-FI ŞİFRESİ");
  text(title, KB_FIELD_X, 2, 2, HOT_INK);
  int title_end = KB_FIELD_X + textWidth(title, 2);
  // Say which case the letter keys type: lower case, capitals, or digits and symbols.
  const char *mode = wifi_plane == 2 ? L("SYMBOLS", "SEMBOL") : wifi_plane == 1 ? L("UPPER", "BÜYÜK") : L("LOWER", "KÜÇÜK");
  int mode_x = title_end + 14;
  text(mode, mode_x, 2, 2, LIT_INK);
  int name_x = mode_x + textWidth(mode, 2) + 14;
  String name = fitText(wifi_pass_ssid, W - KB_FIELD_X - name_x, 2);
  text(name.c_str(), W - KB_FIELD_X - textWidth(name.c_str(), 2), 2, 2, LIT_INK);

  frame(KB_FIELD_X, KB_FIELD_Y, W - 2 * KB_FIELD_X, KB_FIELD_H, DIM);
  // The right end of the field says what a tap on it does; the dots (or the characters themselves) stay left of it.
  const char *hint = wifi_pass_show ? L("HIDE", "GİZLE") : L("SHOW", "GÖSTER");
  int hint_x = W - KB_FIELD_X - 8 - textWidth(hint, 2);
  int room = hint_x - (KB_FIELD_X + 12) - 6;  // room for the dots or characters before the hint
  int inner_y = KB_FIELD_Y + (KB_FIELD_H - 14) / 2;  // the glyph rows at pitch 2
  text(hint, hint_x, inner_y, 2, DIM_INK);
  if (!wifi_pass.length()) {
    text(L("TYPE THE PASSWORD", "ŞİFREYİ YAZ"), KB_FIELD_X + 10, inner_y, 2, DIM_INK);
  } else if (!wifi_pass_show) {
    int n = wifi_pass.length();
    int pitch = n > 1 && (n - 1) * 8 > room ? max(4, room / n) : 8;
    for (int k = 0; k < n; k++) rect(KB_FIELD_X + 12 + k * pitch, KB_FIELD_Y + 9, 5, 5, LIT);
    rect(KB_FIELD_X + 12 + n * pitch, KB_FIELD_Y + 4, 2, KB_FIELD_H - 8, HOT);  // cursor
  } else {
    // The characters as typed; when they do not all fit, the newest ones (the end of the password) are shown.
    const Font &f = *style().font;
    int adv = f.adv * 2;
    int n = wifi_pass.length();
    int from = max(0, n - max(1, room / adv));
    int x = KB_FIELD_X + 12;
    for (int k = from; k < n; k++) {
      char c = wifi_pass[k];
      const char *const *g = keyGlyph(c);
      if (g) {
        sprite(g, 7, x + (adv - 10) / 2, inner_y, 2, LIT);
      } else if (c != ' ') {  // a space is just the gap it leaves
        char label[2] = { c, 0 };
        text(label, x, inner_y, 2, LIT_INK);
      }
      x += adv;
    }
    rect(x, KB_FIELD_Y + 4, 2, KB_FIELD_H - 8, HOT);  // cursor
  }

  const char *const *rows = KB_ROWS[wifi_plane];
  for (int r = 0; r < 3; r++) {
    int n = strlen(rows[r]);
    int row_w = n * KB_KEY_W + (n - 1) * KB_KEY_GAP;
    int x0 = (W - row_w) / 2, y = KB_ROW_Y + r * (KB_ROW_H + KB_ROW_GAP);
    for (int c = 0; c < n; c++) {
      char label[2] = { rows[r][c], 0 };
      drawKey(x0 + c * (KB_KEY_W + KB_KEY_GAP), y, KB_KEY_W, KB_ROW_H, label, false);
    }
  }

  int x = (W - kbCtrlWidth()) / 2;
  for (int i = 0; i < KB_CTRL_COUNT; i++) {
    const KbKeyDef &k = KB_CTRL[i];
    const char *label = k.ctrl == KB_PLANE ? (wifi_plane == 2 ? "ABC" : "?123") : L(k.en, k.tr);
    bool enabled = !(k.ctrl == KB_SHIFT && wifi_plane == 2);  // no case in the symbol plane
    drawKey(x, KB_CTRL_Y, k.w, KB_CTRL_H, label, enabled && (k.ctrl == KB_OK || k.ctrl == KB_CANCEL), enabled);
    x += k.w + KB_CTRL_GAP;
  }
}

// Touches in the keyboard view: a key adds its character, the controls edit or finish. Returns nothing.
static void keyboardTap(int x, int y)
{
  if (x >= KB_FIELD_X && x < W - KB_FIELD_X && y >= KB_FIELD_Y && y < KB_FIELD_Y + KB_FIELD_H) {
    wifi_pass_show = !wifi_pass_show;  // a tap on the field: show what was typed, or hide it again
    state.dirty = true;
    return;
  }
  char ch = 0;
  int ctrl = -1;
  if (y >= KB_ROW_Y && y < KB_ROW_Y + 3 * (KB_ROW_H + KB_ROW_GAP)) {
    int r = (y - KB_ROW_Y) / (KB_ROW_H + KB_ROW_GAP);
    int ry = KB_ROW_Y + r * (KB_ROW_H + KB_ROW_GAP);
    if (y - ry < KB_ROW_H) {
      const char *row = KB_ROWS[wifi_plane][r];
      int n = strlen(row);
      int row_w = n * KB_KEY_W + (n - 1) * KB_KEY_GAP;
      int x0 = (W - row_w) / 2;
      int c = (x - x0) / (KB_KEY_W + KB_KEY_GAP);
      if (x >= x0 && c >= 0 && c < n && x - x0 - c * (KB_KEY_W + KB_KEY_GAP) < KB_KEY_W) {
        ch = row[c];
      }
    }
  } else if (y >= KB_CTRL_Y && y < KB_CTRL_Y + KB_CTRL_H) {
    int cx = (W - kbCtrlWidth()) / 2;
    for (int i = 0; i < KB_CTRL_COUNT; i++) {
      if (x >= cx && x < cx + KB_CTRL[i].w) {
        ctrl = KB_CTRL[i].ctrl;
        break;
      }
      cx += KB_CTRL[i].w + KB_CTRL_GAP;
    }
  }

  bool changed = true;
  if (ctrl >= 0) {
    switch (ctrl) {
      case KB_SHIFT: if (wifi_plane < 2) wifi_plane = 1 - wifi_plane; break;
      case KB_PLANE: wifi_plane = wifi_plane == 2 ? 0 : 2; break;
      case KB_SPACE: if ((int)wifi_pass.length() < KB_MAX_PASS) wifi_pass += ' '; break;
      case KB_DEL: if (wifi_pass.length()) wifi_pass.remove(wifi_pass.length() - 1); break;
      case KB_CANCEL:
        wifi_view = WifiView::List;
        wifi_plane = 0;
        wifi_pass_show = false;
        wifi_pass = "";
        wifi_pass_ssid = "";
        break;
      case KB_OK:
        if ((int)wifi_pass.length() < KB_MIN_PASS) {
          wifiNote("PASSWORD: AT LEAST 8 CHARACTERS", "ŞİFRE EN AZ 8 KARAKTER", 2500);
        } else {
          Net_WifiConnectPassword(wifi_pass_ssid, wifi_pass);
          wifi_view = WifiView::List;
          wifi_plane = 0;
          wifi_pass_show = false;
        }
        break;
    }
  } else if (ch) {
    if ((int)wifi_pass.length() < KB_MAX_PASS) wifi_pass += ch;
  } else {
    changed = false;
  }
  if (changed) state.dirty = true;
}

static void openKeyboard(int i)
{
  String ssid = Net_WifiSsid(i);
  if (wifi_pass_ssid != ssid) {  // a different network: start from an empty field
    wifi_pass = "";
    wifi_pass_ssid = ssid;
  }
  wifi_plane = 0;
  wifi_pass_show = false;
  wifi_view = WifiView::Password;
  state.dirty = true;
}

// Touches in the list view: the header opens the current connection; a row joins (or asks for its password); an
// empty spot (or an empty list) scans again.
static void wifiListTap(int y)
{
  if (y < WIFI_ROW_Y) {
    wifi_view = WifiView::Info;
    state.dirty = true;
    return;
  }
  int n = Net_WifiCount();
  int r = (y - WIFI_ROW_Y) / WIFI_ROW_H;
  int i = wifiTop() + r;
  bool onRow = r >= 0 && r < WIFI_ROWS && i >= 0 && i < n && y - (WIFI_ROW_Y + r * WIFI_ROW_H) < WIFI_ROW_H;
  if (!onRow) {
    if (Net_WifiScanState() != -1 && !Net_WifiBusy()) {
      Net_WifiScanStart();
      wifi_rescan_at = millis() + WIFI_RESCAN_MS;
    }
    return;
  }
  wifi_sel = i;
  String ssid = Net_WifiSsid(i);
  if (Net_WifiConnectingTo(ssid)) {
    return;
  }
  if (Net_WifiIsCurrent(i)) {
    wifiNote("ALREADY CONNECTED", "ZATEN BAĞLI", 1500);
    return;
  }
  if (!Net_WifiConnect(i)) {
    openKeyboard(i);  // no password known for it: type it
  }
  state.dirty = true;
}

bool SettingsUi_Modal()
{
  return sel == WIFI && wifi_view == WifiView::Password;
}

void SettingsUi_Draw()
{
  clear();
  if (SettingsUi_Modal()) {
    drawKeyboard();  // the password keyboard needs the whole bar
    if (wifiNoteOn()) {
      ClockFaces_Banner(wifi_note);  // e.g. the password was too short to send
    }
    return;
  }
  drawList();
  clip(PX0 - 4, 0, W, H);
  if (sel == HELP) {
    const HelpPage &h = HELP_PAGES[help_page];
    char corner[8];
    snprintf(corner, sizeof(corner), "%d/%d", help_page + 1, HELP_COUNT);
    drawLines(L(h.title_en, h.title_tr), settings::tr() ? h.tr : h.en, 4, false, corner);
  } else if (sel == WIFI) {
    if (wifi_view == WifiView::Info) {
      drawWifiInfo();
    } else {
      drawWifiList();
    }
  } else if (sel == ABOUT) {
    String host = state.name + ".local/settings";
    String news = String(L("NEW: ", "YENİ: ")) + UpdateCheck_Newer();
    const char *p[4] = { "PHOSPHOR " FW_VERSION, L("MORE ON YOUR PHONE:", "TELEFONDAN DAHA FAZLASI:"), host.c_str(),
                         "github.com/melihkoray/phosphor" };
    if (*UpdateCheck_Newer()) {  // a newer release is out: say so, with where to get it (the device never installs it)
      p[1] = news.c_str();
      p[2] = UpdateCheck_Site();
      p[3] = host.c_str();
    }
    drawLines(L("ABOUT", "HAKKINDA"), p, 4, true);
  } else if (sel == POWER) {
    const char *p[3] = { L("TAP TWICE TO POWER OFF", "KAPATMAK İÇİN İKİ KEZ DOKUN"),
                         L("BATTERY: THE BOARD TURNS OFF", "PİLDE: CİHAZ KAPANIR"),
                         L("USB: ONLY THE SCREEN GOES OFF", "USB'DE: SADECE EKRAN KAPANIR") };
    drawLines(L("POWER OFF", "GÜÇ KAPAT"), p, 3, true);
  } else {
    drawValue();
  }
  noClip();
  if (sel == WIFI && wifiConfirming()) {
    ClockFaces_Banner(L("HOLD AGAIN: FORGET WI-FI + SETUP", "TEKRAR BASILI TUT: WI-FI UNUT + KURULUM"));
  } else if (sel == POWER && powerConfirming()) {
    ClockFaces_Banner(L("TAP AGAIN: POWER OFF", "TEKRAR DOKUN: KAPAT"));
  } else if (sel == WIFI && wifiNoteOn()) {
    ClockFaces_Banner(wifi_note);
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Touch
// ---------------------------------------------------------------------------------------------------------------------

void SettingsUi_Step(int dir)
{
  if (sel == WIFI) {
    if (wifi_view == WifiView::Password) return;
    if (wifi_view == WifiView::Info) {
      wifi_view = WifiView::List;
      state.dirty = true;
      return;
    }
    int n = Net_WifiCount();
    if (n > 0) {  // walk the networks; tap the left column (or swipe sideways) to leave the item
      wifi_sel = constrain(wifi_sel + dir, 0, n - 1);
      state.dirty = true;
      return;
    }
  }
  sel = constrain(sel + dir, 0, ITEM_COUNT - 1);
  if (sel != POWER) power_confirm_until = 0;  // stepping away disarms Power off
}

// Same path as holding BOOT for 5 s: notice, then forget the network and open the setup portal.
void SettingsUi_Hold()
{
  if (sel != WIFI || wifi_view == WifiView::Password) return;
  if (!wifiConfirming()) {
    wifi_confirm_until = millis() + 5000;
    return;
  }
  wifi_confirm_until = 0;
  board().setDisplayOn(true);
  board().showNotice(L("Resetting Wi-Fi", "Wi-Fi sıfırlanıyor"), L("The setup network will open", "Kurulum ağı açılacak"));
  delay(1500);
  Net_ResetWifi();
}

void SettingsUi_Select(int item, int page)
{
  int was = sel;
  sel = constrain(item, 0, ITEM_COUNT - 1);
  help_page = constrain(page, 0, HELP_COUNT - 1);
  if (sel != POWER) power_confirm_until = 0;
  if (sel != WIFI || was != WIFI) wifi_view = WifiView::List;
}

void SettingsUi_Tap(int x, int y)
{
  if (SettingsUi_Modal()) {
    keyboardTap(x, y);
    return;
  }
  if (x < DIV_X + 8) {
    int r = constrain((y - ROW_Y + ROW_H / 4) / ROW_H, 0, ROWS - 1);
    sel = listTop() + r;
    if (sel != POWER) power_confirm_until = 0;
    return;
  }
  if (sel == WIFI) {
    if (wifi_view == WifiView::Info) {
      wifi_view = WifiView::List;
      if (Net_WifiScanState() != -1 && !Net_WifiBusy()) {
        Net_WifiScanStart();
        wifi_rescan_at = millis() + WIFI_RESCAN_MS;
      }
      state.dirty = true;
    } else {
      wifiListTap(y);
    }
    return;
  }
  if (sel == ABOUT) return;
  if (sel == POWER) {
    // Power off asks twice: the first tap in the panel arms it for 5 s, the second one does it.
    if (powerConfirming()) {
      power_confirm_until = 0;
      board().powerOff();
    } else {
      power_confirm_until = millis() + 5000;
    }
    return;
  }
  if (sel == HELP) {
    change(x < (PX0 + PX1) / 2 ? -1 : 1);
    return;
  }
  if (x < ZONE_L) change(-1);
  else if (x > ZONE_R) change(1);
  else if (sel == CITY) startLookup();
  else if (sel == PAGES) Gadget_PageSetShown(page_sel, !Gadget_PageShown(page_sel));
  else change(1);
}

#endif
