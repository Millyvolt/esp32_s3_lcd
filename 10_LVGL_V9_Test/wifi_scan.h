#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#define WIFI_SCAN_RUNNING (-1)
#define WIFI_SCAN_FAILED  (-2)

#define WIFI_CONNECT_RUNNING 0
#define WIFI_CONNECT_OK      1
#define WIFI_CONNECT_FAIL    (-1)

typedef struct {
  char ssid[33];
  int rssi;
  int open;
} wifi_ap_t;

void wifi_scan_init(void);
void wifi_scan_start(void);
int wifi_scan_status(void);
int wifi_scan_copy(wifi_ap_t *out, int max);
void wifi_scan_stop(void);

void wifi_connect(const char *ssid, const char *password);
int wifi_connect_status(void);
void wifi_connect_cancel(void);
void wifi_current_ssid(char *buf, int buflen);

#ifdef __cplusplus
}
#endif
