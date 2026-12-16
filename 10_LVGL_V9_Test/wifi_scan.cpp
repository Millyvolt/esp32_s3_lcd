#include <WiFi.h>
#include <stdio.h>
#include "wifi_scan.h"

static bool connecting = false;
static uint32_t connect_started_ms = 0;

void wifi_scan_init(void)
{
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
}

void wifi_scan_start(void)
{
  WiFi.scanDelete();
  WiFi.scanNetworks(true);
}

int wifi_scan_status(void)
{
  return WiFi.scanComplete();
}

int wifi_scan_copy(wifi_ap_t *out, int max)
{
  int count = WiFi.scanComplete();
  if (count < 0) {
    return count;
  }
  if (count > max) {
    count = max;
  }
  for (int i = 0; i < count; i++) {
    String ssid = WiFi.SSID(i);
    if (ssid.length() == 0) {
      snprintf(out[i].ssid, sizeof(out[i].ssid), "(hidden)");
    } else {
      snprintf(out[i].ssid, sizeof(out[i].ssid), "%s", ssid.c_str());
    }
    out[i].rssi = WiFi.RSSI(i);
    out[i].open = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN) ? 1 : 0;
  }
  return count;
}

void wifi_scan_stop(void)
{
  WiFi.scanDelete();
}

void wifi_connect(const char *ssid, const char *password)
{
  WiFi.disconnect(false, false);
  if (password == NULL || password[0] == '\0') {
    WiFi.begin(ssid);
  } else {
    WiFi.begin(ssid, password);
  }
  connect_started_ms = millis();
  connecting = true;
}

int wifi_connect_status(void)
{
  if (WiFi.status() == WL_CONNECTED) {
    connecting = false;
    return WIFI_CONNECT_OK;
  }
  if (!connecting) {
    return WIFI_CONNECT_FAIL;
  }
  wl_status_t state = WiFi.status();
  if (state == WL_CONNECT_FAILED || state == WL_NO_SSID_AVAIL || (millis() - connect_started_ms) > 15000) {
    connecting = false;
    return WIFI_CONNECT_FAIL;
  }
  return WIFI_CONNECT_RUNNING;
}

void wifi_connect_cancel(void)
{
  connecting = false;
  WiFi.disconnect(false, false);
}

void wifi_current_ssid(char *buf, int buflen)
{
  if (WiFi.status() != WL_CONNECTED || buflen <= 0) {
    if (buflen > 0) {
      buf[0] = '\0';
    }
    return;
  }
  String ssid = WiFi.SSID();
  snprintf(buf, buflen, "%s", ssid.c_str());
}
