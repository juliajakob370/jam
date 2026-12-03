#include <Arduino.h>
#include <TFT_eSPI.h>
#include <WiFi.h>

#include <string>

#include "jam_secrets.h"
#include "overlay.h"
#include "spotify.h"

// Now-playing text screen (ticket 03) plus the playlist-to-GIF choice and
// overlay helpers (tickets 05 and 09). GIF playback and touch come later:
// until then the screen shows which GIF *would* play.

constexpr uint8_t BOOT_BUTTON = 0;
constexpr uint32_t POLL_INTERVAL_MS = 3000;
constexpr uint32_t WIFI_TIMEOUT_MS = 20000;
constexpr int SCREEN_W = 320;
constexpr int BAR_Y = 226, BAR_H = 4;

constexpr int TEXT_X = 10, TEXT_W = SCREEN_W - 20;  // visible text area
constexpr int TITLE_Y = 90, ARTIST_Y = 130;

TFT_eSPI tft;
TFT_eSprite line(&tft);  // off-screen strip so scrolling text doesn't flicker
SpotifyClient spotify;

NowPlaying now;
bool havePlayback = false;
String statusLine;            // shown when there's no playback or something is wrong
uint32_t lastPollMs = 0;
uint32_t lastPollAtProgress = 0;  // millis() when `now.progressMs` was read
uint32_t trackStartedMs = 0;      // when the current title appeared; scroll restarts here
int titleW = 0, artistW = 0;      // pixel widths of the current title and artist

void showMessage(const String& line1, const String& line2 = "", uint16_t color = TFT_WHITE) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(color, TFT_BLACK);
  tft.drawCentreString(line1, SCREEN_W / 2, 100, 4);
  if (line2.length()) tft.drawCentreString(line2, SCREEN_W / 2, 140, 2);
}

bool connectWifi() {
  if (String(WIFI_SSID).isEmpty()) {
    showMessage("No WiFi set", "run tools/setup_wizard.sh", TFT_YELLOW);
    return false;
  }
  showMessage("Connecting...", WIFI_SSID, TFT_CYAN);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < WIFI_TIMEOUT_MS) delay(200);
  if (WiFi.status() != WL_CONNECTED) {
    showMessage("WiFi failed", "check name/password (2.4 GHz only)", TFT_RED);
    return false;
  }
  return true;
}

int textPx(const std::string& s, int font) { return tft.textWidth(s.c_str(), font); }

// Draws one line of text. Fits: centred. Too long: scrolls left and loops.
// Falls back to "..." cutting if the off-screen strip couldn't be allocated.
void drawLine(const String& text, int textW, int font, int y, uint16_t color, uint32_t elapsedMs) {
  int h = tft.fontHeight(font);
  if (textW <= TEXT_W) {
    tft.setTextColor(color, TFT_BLACK);
    tft.drawCentreString(text, SCREEN_W / 2, y, font);
    return;
  }
  if (!line.created()) {
    auto measure = [font](const std::string& s) { return textPx(s, font); };
    std::string cut = truncateToWidth(text.c_str(), TEXT_W, measure);
    tft.setTextColor(color, TFT_BLACK);
    tft.drawCentreString(cut.c_str(), SCREEN_W / 2, y, font);
    return;
  }
  const int gap = 40;
  int off = marqueeOffset(elapsedMs, textW, TEXT_W, gap);
  line.fillSprite(TFT_BLACK);
  line.setTextColor(color, TFT_BLACK);
  line.setTextDatum(TL_DATUM);
  line.drawString(text, -off, 0, font);
  line.drawString(text, -off + textW + gap, 0, font);  // second copy makes the loop seamless
  line.pushSprite(TEXT_X, y, 0, 0, TEXT_W, h);
}

void drawNowPlaying() {
  tft.fillRect(0, 0, SCREEN_W, BAR_Y - 2, TFT_BLACK);
  titleW = textPx(now.title.c_str(), 4);
  artistW = textPx(now.artist.c_str(), 2);
  trackStartedMs = millis();
  drawLine(now.title, titleW, 4, TITLE_Y, TFT_WHITE, 0);
  drawLine(now.artist, artistW, 2, ARTIST_Y, TFT_LIGHTGREY, 0);
  if (!now.playing) {
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.drawCentreString("paused", SCREEN_W / 2, 160, 2);
  }
}

// Called every frame: only lines that don't fit are redrawn.
void animateLines() {
  uint32_t elapsed = millis() - trackStartedMs;
  if (titleW > TEXT_W) drawLine(now.title, titleW, 4, TITLE_Y, TFT_WHITE, elapsed);
  if (artistW > TEXT_W) drawLine(now.artist, artistW, 2, ARTIST_Y, TFT_LIGHTGREY, elapsed);
}

void drawProgress() {
  uint32_t progress = now.progressMs;
  if (now.playing) progress += millis() - lastPollAtProgress;
  int filled = progressWidth(progress, now.durationMs, SCREEN_W);
  tft.fillRect(0, BAR_Y, filled, BAR_H, TFT_GREEN);
  tft.fillRect(filled, BAR_Y, SCREEN_W - filled, BAR_H, 0x2104);  // dark grey track
}

void setup() {
  Serial.begin(115200);
  pinMode(BOOT_BUTTON, INPUT_PULLUP);
  tft.init();
  tft.setRotation(1);
  line.createSprite(TEXT_W, tft.fontHeight(4));  // may fail on low memory: drawLine then cuts with "..."
  spotify.begin();
  if (!spotify.configured()) {
    showMessage("No Spotify login", "run tools/setup_wizard.sh", TFT_YELLOW);
    return;
  }
  connectWifi();
}

void loop() {
  if (!spotify.configured()) { delay(1000); return; }

  if (WiFi.status() != WL_CONNECTED) {
    if (!connectWifi()) { delay(5000); return; }
    lastPollMs = 0;  // poll right away
  }

  uint32_t t = millis();
  if (lastPollMs == 0 || t - lastPollMs >= POLL_INTERVAL_MS) {
    lastPollMs = t ? t : 1;
    NowPlaying next;
    String error;
    PollResult r = spotify.poll(next, error);

    bool changed = false;
    String newStatus;
    if (r == PollResult::Playing) {
      changed = !havePlayback || next.title != now.title || next.artist != now.artist ||
                next.playing != now.playing;
      now = next;
      lastPollAtProgress = t;
      havePlayback = true;
      newStatus = "";
    } else {
      havePlayback = false;
      newStatus = (r == PollResult::Nothing) ? "Nothing playing" : error;
    }

    if (r == PollResult::Playing) {
      if (changed || statusLine.length()) { tft.fillScreen(TFT_BLACK); drawNowPlaying(); }
      Serial.printf("now: %s - %s (%s)\n", now.title.c_str(), now.artist.c_str(), now.contextUri.c_str());
    } else if (newStatus != statusLine) {
      showMessage(newStatus, "", r == PollResult::Error ? TFT_RED : TFT_WHITE);
    }
    statusLine = newStatus;
  }

  if (havePlayback) {
    animateLines();
    drawProgress();
  }
  delay(33);  // ~30 fps keeps the scroll smooth
}
