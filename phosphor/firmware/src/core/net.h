#pragma once

#include <Arduino.h>

// Connects to saved Wi-Fi or opens the setup portal, then starts mDNS, NTP and the HTTP API.
// Never blocks: with a saved network it joins in the background, so the gadget is on screen at once.
void Net_Begin(bool force_portal);
void Net_Loop();
bool Net_Connected();
String Net_Ip();
int Net_Rssi();
// Forgets the saved Wi-Fi network (the networks remembered on the board stay) and restarts into the setup portal.
void Net_ResetWifi();
// POSIX TZ string, e.g. "<+03>-3"; kept in NVS for the next boot, the RTC is resynced.
void Net_SetTimezone(const char *posix_tz);

// Setup portal (first boot, or after a Wi-Fi reset) and its screen. The portal is non-blocking and served by
// Net_Loop(); the setup screen stays up until it is tapped away or the portal closes.
bool Net_PortalActive();  // the setup access point and its web page are open
String Net_PortalName();  // the access point's name, e.g. Phosphor-Setup-1A2B
bool Net_SetupShowing();  // the setup screen should stay on the panel
void Net_DismissSetup();  // a tap on the setup screen: back to the gadget, the portal stays open
void Net_SetupDraw();     // paints the setup screen again (wake from screen off, brightness overlay)

// Settings > WI-FI: an asynchronous scan, the network list, remembered passwords and connecting.
enum NetWifiState : uint8_t { NET_WIFI_IDLE = 0, NET_WIFI_CONNECTING, NET_WIFI_CONNECTED, NET_WIFI_FAILED };

void Net_WifiScanStart();  // async scan (ignored while a join is running)
int Net_WifiScanState();   // -1 scanning, -2 failed / none yet, else the number of networks listed below
int Net_WifiCount();       // networks in the last finished scan, strongest first
String Net_WifiSsid(int i);
int Net_WifiRssi(int i);
bool Net_WifiOpen(int i);
bool Net_WifiIsCurrent(int i);  // the network the board is on now
bool Net_WifiRemembered(int i);  // joins with one tap: open, the saved network, or a password remembered on the board
bool Net_WifiConnect(int i);    // false = needs a password (Net_WifiConnectPassword) or the row is invalid
void Net_WifiConnectPassword(const String &ssid, const String &password);
int Net_WifiConnectState();   // NetWifiState of the last or running attempt
bool Net_WifiConnectingTo(const String &ssid);  // the attempt in flight is for this network
void Net_WifiClearResult();   // back to NET_WIFI_IDLE once the UI has shown the outcome
bool Net_WifiBusy();          // scanning or joining: keep redrawing the list
void Net_WifiTick();          // Net_Loop: collects the scan, follows the join
