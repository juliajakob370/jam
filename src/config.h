#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Playlist-to-GIF config read from the microSD card (/jam.conf).
//
//   # comment
//   default = idle.gif            (required: shown for anything unmapped)
//   dim_after_minutes = 5         (optional, default 5)
//   37i9dQZF1DXcBWIGoYBM5M = chill.gif    (playlist ID or spotify:playlist:ID URI)
struct JamConfig {
  std::string defaultGif;
  uint32_t dimAfterMinutes = 5;
  std::vector<std::pair<std::string, std::string>> playlists;  // ID -> GIF file
};

// Returns true on success. On failure `error` holds a one-line message with the
// line number, and `out` is left unusable. Never throws.
bool parseConfig(const std::string& text, JamConfig& out, std::string& error);

// Last segment of a Spotify URI ("spotify:playlist:abc" -> "abc"); bare IDs pass through.
std::string spotifyId(const std::string& uriOrId);

// GIF for a playback context URI. Anything that isn't a mapped playlist
// (albums, algorithmic playlists, unknown, empty) gets the default.
std::string gifForContext(const JamConfig& cfg, const std::string& contextUri);
