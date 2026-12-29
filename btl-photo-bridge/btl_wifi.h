// Saved Wi-Fi networks (home, travel router, phone hotspot) and when to look for them.
// No Arduino code in here, so it can be tested on a computer.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

#define WIFI_MAX 5

struct WifiNet  { std::string ssid, pass; };
struct WifiSeen { std::string ssid; int rssi, channel; };

// Newest first. Adding one that's already saved updates its password; past WIFI_MAX the oldest goes.
inline void wifiAdd(std::vector<WifiNet>& nets, const std::string& ssid, const std::string& pass) {
  if (ssid.empty()) return;
  for (size_t i = 0; i < nets.size(); i++) if (nets[i].ssid == ssid) { nets.erase(nets.begin() + i); break; }
  nets.insert(nets.begin(), WifiNet{ ssid, pass });
  if (nets.size() > WIFI_MAX) nets.resize(WIFI_MAX);
}
inline bool wifiForget(std::vector<WifiNet>& nets, const std::string& ssid) {
  for (size_t i = 0; i < nets.size(); i++) if (nets[i].ssid == ssid) { nets.erase(nets.begin() + i); return true; }
  return false;
}

struct WifiTry { int net; int channel; int rssi; };      // channel 0 = unknown (a hidden network)
// Which saved networks to try after a scan, strongest first. If none was seen but a hidden one is
// around, the newest saved network is tried in case that's the one.
inline std::vector<WifiTry> wifiOrder(const std::vector<WifiNet>& nets, const std::vector<WifiSeen>& seen) {
  std::vector<WifiTry> out;
  bool hidden = false;
  for (auto& s : seen) if (s.ssid.empty()) hidden = true;
  for (size_t n = 0; n < nets.size(); n++) {
    WifiTry t{ (int)n, 0, -1000 };
    for (auto& s : seen) if (s.ssid == nets[n].ssid && s.rssi > t.rssi) { t.rssi = s.rssi; t.channel = s.channel; }
    if (t.rssi == -1000) continue;
    size_t at = 0;
    while (at < out.size() && out[at].rssi >= t.rssi) at++;
    out.insert(out.begin() + at, t);
  }
  if (out.empty() && hidden && !nets.empty()) out.push_back(WifiTry{ 0, 0, -1000 });
  return out;
}

// Looking for Wi-Fi takes the radio off the bridge's own network for a moment, which would stall the camera
// or printer. So: never while a photo is on its way or printing, nor for a minute after, and less and less
// often once a network is gone (3 s, 30 s, 1 min, 2 min, then every 5 minutes).
struct WifiPlan {
  bool ever = false;                 // connected at some point since power-on
  int misses = 0;
  uint32_t next = 0;
  bool wasBusy = false; uint32_t lastBusy = 0;
  bool forced = false;               // "Look for Wi-Fi now" on the page

  void busyNow(bool busy, uint32_t now) { if (busy) { wasBusy = true; lastBusy = now; } else if (wasBusy && now - lastBusy > 60000) wasBusy = false; }
  void connected() { ever = true; misses = 0; forced = false; }
  void lost(uint32_t now) { misses = 0; next = now + 3000; }
  void notAtStart(uint32_t now) { misses = 4; next = now + 300000; }
  void missed(uint32_t now) {
    static const uint32_t gap[] = { 30000, 60000, 120000, 300000 };
    next = now + gap[misses < 3 ? misses : 3];
    if (misses < 100) misses++;
    forced = false;
  }
  void force(uint32_t now) { forced = true; next = now; }
  // clients = devices on the bridge's own network. If no saved Wi-Fi was there since power-on, this is
  // probably the field, and a camera or printer connected here comes first.
  bool mayLook(uint32_t now, bool busy, int clients) const {
    if (busy || (int32_t)(now - next) < 0) return false;
    if (forced) return true;
    if (wasBusy) return false;
    return ever || clients == 0;
  }
};
