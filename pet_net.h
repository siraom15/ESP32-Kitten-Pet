// =====================================================================
//  pet_net.h - WiFi + clock (NTP)
// =====================================================================
#pragma once

void startWiFi();          // connect + wait up to 15 s for the clock
void logNetworkState();    // print WiFi / clock changes to Serial (call every second)
void handleOTA();          // upload over WiFi: starts once WiFi is up, then call every loop
