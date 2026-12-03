// Host-side tests for the board-independent logic. Run: tests/host/run.sh
#include <cassert>
#include <cstdio>
#include "../../src/config.h"
#include "../../src/overlay.h"

static bool fails(const std::string& text, const std::string& expectInMsg) {
  JamConfig c; std::string err;
  bool ok = parseConfig(text, c, err);
  if (ok || err.find(expectInMsg) == std::string::npos) {
    std::printf("expected failure containing '%s', got ok=%d err='%s'\n", expectInMsg.c_str(), ok, err.c_str());
    return false;
  }
  return true;
}

int main() {
  JamConfig c; std::string err;
  const char* good =
      "# my playlists\n\ndefault = idle.gif\ndim_after_minutes = 10\n"
      "37i9dQZF1DXcBWIGoYBM5M = chill.gif\nspotify:playlist:ABC123 = rock.GIF\n";
  assert(parseConfig(good, c, err));
  assert(c.defaultGif == "idle.gif" && c.dimAfterMinutes == 10 && c.playlists.size() == 2);

  assert(gifForContext(c, "spotify:playlist:37i9dQZF1DXcBWIGoYBM5M") == "chill.gif");
  assert(gifForContext(c, "spotify:playlist:ABC123") == "rock.GIF");
  assert(gifForContext(c, "spotify:playlist:unknown") == "idle.gif");
  assert(gifForContext(c, "spotify:album:37i9dQZF1DXcBWIGoYBM5M") == "idle.gif");  // album, same ID
  assert(gifForContext(c, "") == "idle.gif");

  assert(fails("dim_after_minutes = 5\n", "missing 'default"));
  assert(fails("default = idle.gif\nnonsense\n", "line 2"));
  assert(fails("default = idle.png\n", "line 1"));
  assert(fails("default = a.gif\nbad id! = b.gif\n", "not a playlist ID"));
  assert(fails("default = a.gif\nabc = b.gif\nabc = c.gif\n", "twice"));
  assert(fails("default = a.gif\ndim_after_minutes = soon\n", "whole number"));
  assert(parseConfig("default = a.gif\r\nabc = b.gif\r\n", c, err));  // Windows line endings

  auto m = [](const std::string& s) { return static_cast<int>(s.size()) * 10; };
  assert(truncateToWidth("short", 100, m) == "short");
  assert(truncateToWidth("a very long song title", 100, m) == "a very...");
  assert(truncateToWidth("anything", 20, m) == "...");

  assert(progressWidth(0, 1000, 200) == 0);
  assert(progressWidth(500, 1000, 200) == 100);
  assert(progressWidth(2000, 1000, 200) == 200);
  assert(progressWidth(5, 0, 200) == 0);

  assert(marqueeOffset(0, 100, 200) == 0);                 // fits: never moves
  assert(marqueeOffset(0, 400, 300) == 0);                 // starts paused
  assert(marqueeOffset(1499, 400, 300) == 0);
  assert(marqueeOffset(2500, 400, 300) == 40);             // 1s of travel at 40 px/s
  uint32_t loop = 1500 + (440 * 1000 / 40);                // pause + one full period
  assert(marqueeOffset(loop, 400, 300) == 0);              // wraps back to the start
  assert(marqueeOffset(loop - 1, 400, 300) >= 439);        // just before the wrap, nearly a full period

  std::puts("all host tests passed");
}
