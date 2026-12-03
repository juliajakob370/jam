#pragma once
#include <Arduino.h>

#include "jam_secrets.h"

struct NowPlaying {
  bool playing = false;
  String title;
  String artist;
  String contextUri;  // e.g. "spotify:playlist:..." (empty if Spotify gives none)
  uint32_t progressMs = 0;
  uint32_t durationMs = 0;
};

enum class PollResult { Playing, Nothing, Error };

class SpotifyClient {
 public:
  // Loads the refresh token (saved copy first, then the one baked in from .env).
  void begin();
  bool configured() const { return refreshToken_.length() > 0 && String(SPOTIFY_CLIENT_ID).length() > 0; }

  // Asks Spotify what's playing. Refreshes the access token when needed.
  // On Error, `error` holds a short message for the screen.
  PollResult poll(NowPlaying& out, String& error);

 private:
  bool refreshAccessToken(String& error);

  String refreshToken_;
  String accessToken_;
  uint32_t expiresAtMs_ = 0;
};
