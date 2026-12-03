#include "spotify.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFiClientSecure.h>

namespace {
constexpr uint32_t REFRESH_MARGIN_MS = 60 * 1000;  // refresh a minute before expiry
Preferences prefs;
}  // namespace

void SpotifyClient::begin() {
  prefs.begin("jam", false);
  // Spotify can rotate the refresh token; the newest copy lives in flash.
  refreshToken_ = prefs.getString("rt", "");
  if (refreshToken_.isEmpty()) refreshToken_ = SPOTIFY_REFRESH_TOKEN;
}

bool SpotifyClient::refreshAccessToken(String& error) {
  WiFiClientSecure tls;
  tls.setInsecure();  // personal device: skips certificate pinning to keep the build simple
  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(tls, "https://accounts.spotify.com/api/token")) {
    error = "token: can't connect";
    return false;
  }
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");

  // Tokens are URL-safe, so no escaping is needed.
  String body = "grant_type=refresh_token&refresh_token=" + refreshToken_ +
                "&client_id=" + String(SPOTIFY_CLIENT_ID);
  int code = http.POST(body);
  if (code != 200) {
    error = code > 0 ? "token: HTTP " + String(code) : "token: no response";
    http.end();
    return false;
  }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, http.getStream());
  http.end();
  if (err || !doc["access_token"].is<const char*>()) {
    error = "token: bad reply";
    return false;
  }

  accessToken_ = doc["access_token"].as<String>();
  uint32_t lifetimeMs = (doc["expires_in"] | 3600) * 1000UL;
  expiresAtMs_ = millis() + (lifetimeMs > REFRESH_MARGIN_MS ? lifetimeMs - REFRESH_MARGIN_MS : 0);

  if (doc["refresh_token"].is<const char*>()) {
    String rotated = doc["refresh_token"].as<String>();
    if (rotated != refreshToken_) {
      refreshToken_ = rotated;
      prefs.putString("rt", refreshToken_);
    }
  }
  return true;
}

PollResult SpotifyClient::poll(NowPlaying& out, String& error) {
  if (!configured()) {
    error = "no Spotify login: run tools/setup_wizard.sh";
    return PollResult::Error;
  }
  // Signed subtraction handles millis() wraparound.
  if (accessToken_.isEmpty() || static_cast<int32_t>(millis() - expiresAtMs_) >= 0) {
    if (!refreshAccessToken(error)) return PollResult::Error;
  }

  for (int attempt = 0; attempt < 2; attempt++) {
    WiFiClientSecure tls;
    tls.setInsecure();
    HTTPClient http;
    http.setTimeout(8000);
    if (!http.begin(tls, "https://api.spotify.com/v1/me/player/currently-playing")) {
      error = "spotify: can't connect";
      return PollResult::Error;
    }
    http.addHeader("Authorization", "Bearer " + accessToken_);
    int code = http.GET();

    if (code == 401 && attempt == 0) {  // token expired early: refresh once and retry
      http.end();
      if (!refreshAccessToken(error)) return PollResult::Error;
      continue;
    }
    if (code == 204) {
      http.end();
      return PollResult::Nothing;
    }
    if (code != 200) {
      error = code > 0 ? "spotify: HTTP " + String(code) : "spotify: no response";
      http.end();
      return PollResult::Error;
    }

    // Keep only the fields we use so the reply fits in RAM.
    JsonDocument filter;
    filter["is_playing"] = true;
    filter["progress_ms"] = true;
    filter["context"]["uri"] = true;
    filter["item"]["name"] = true;
    filter["item"]["duration_ms"] = true;
    filter["item"]["artists"][0]["name"] = true;

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    http.end();
    if (err) {
      error = "spotify: bad reply";
      return PollResult::Error;
    }
    if (doc["item"].isNull()) return PollResult::Nothing;  // e.g. an ad or unknown media

    out.playing = doc["is_playing"] | false;
    out.title = doc["item"]["name"] | "";
    out.artist = doc["item"]["artists"][0]["name"] | "";
    out.contextUri = doc["context"]["uri"] | "";
    out.progressMs = doc["progress_ms"] | 0;
    out.durationMs = doc["item"]["duration_ms"] | 0;
    return PollResult::Playing;
  }
  error = "spotify: auth failed";
  return PollResult::Error;
}
