#include "config.h"

#include <cctype>
#include <sstream>

namespace {

std::string trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) a++;
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) b--;
  return s.substr(a, b - a);
}

bool endsWithGif(const std::string& s) {
  if (s.size() < 5) return false;
  std::string ext = s.substr(s.size() - 4);
  for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return ext == ".gif";
}

bool isId(const std::string& s) {
  if (s.empty()) return false;
  for (char c : s)
    if (!std::isalnum(static_cast<unsigned char>(c))) return false;
  return true;
}

}  // namespace

std::string spotifyId(const std::string& uriOrId) {
  size_t pos = uriOrId.rfind(':');
  return pos == std::string::npos ? uriOrId : uriOrId.substr(pos + 1);
}

bool parseConfig(const std::string& text, JamConfig& out, std::string& error) {
  out = JamConfig{};
  std::istringstream in(text);
  std::string raw;
  int lineNo = 0;
  auto fail = [&](const std::string& msg) {
    error = "line " + std::to_string(lineNo) + ": " + msg;
    return false;
  };

  while (std::getline(in, raw)) {
    lineNo++;
    std::string line = trim(raw);
    if (line.empty() || line[0] == '#') continue;

    size_t eq = line.find('=');
    if (eq == std::string::npos) return fail("expected key = value");
    std::string key = trim(line.substr(0, eq));
    std::string value = trim(line.substr(eq + 1));
    if (key.empty() || value.empty()) return fail("expected key = value");

    if (key == "default") {
      if (!endsWithGif(value)) return fail("default must be a .gif file name");
      out.defaultGif = value;
    } else if (key == "dim_after_minutes") {
      for (char c : value)
        if (!std::isdigit(static_cast<unsigned char>(c))) return fail("dim_after_minutes must be a whole number");
      if (value.size() > 4) return fail("dim_after_minutes is too large");
      out.dimAfterMinutes = static_cast<uint32_t>(std::stoul(value));
    } else {
      std::string id = spotifyId(key);
      if (!isId(id)) return fail("'" + key + "' is not a playlist ID");
      if (!endsWithGif(value)) return fail("'" + value + "' must be a .gif file name");
      for (auto& p : out.playlists)
        if (p.first == id) return fail("playlist " + id + " is listed twice");
      out.playlists.emplace_back(id, value);
    }
  }

  if (out.defaultGif.empty()) {
    error = "missing 'default = something.gif'";
    return false;
  }
  return true;
}

std::string gifForContext(const JamConfig& cfg, const std::string& contextUri) {
  // Only playlist contexts map to GIFs: an album ID could never be a playlist key.
  if (contextUri.rfind("spotify:playlist:", 0) == 0) {
    std::string id = spotifyId(contextUri);
    for (const auto& p : cfg.playlists)
      if (p.first == id) return p.second;
  }
  return cfg.defaultGif;
}
