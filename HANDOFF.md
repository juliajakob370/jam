# Handoff: where jam stands

Written 2026-12-03 for a fresh Claude Code session on another computer. Read this, then `PARTS.md` and the tickets in `.scratch/jam/issues/`.

jam is a Spotify "now playing" desk display on an ESP32-2432S028R (the "Cheap Yellow Display"). It plays a GIF per playlist, shows title and artist, and takes touch controls.

## What's done

| Ticket | State |
|---|---|
| 02 Setup wizard | **Written, never run.** `tools/setup_wizard.sh`. Run it on the machine with the browser. |
| 03 Now-playing text | **Compiles, untested on the board.** `src/spotify.*`, `src/main.cpp`. |
| 05 Playlist-to-GIF mapping | **Parser and selection logic done and host-tested.** Not wired to GIF playback (needs #04). |
| 09 Overlay and progress bar | **Partly done.** Scrolling long titles (looping marquee), progress bar and `...` fallback exist. Not drawn over a GIF yet. |
| 01, 04, 06, 07, 08, 10 | Not started. 01, 04, 06, 07 need the board. |

## Do these first, in order

1. **Install PlatformIO**, then `pio run`. It should build with no `.env`. The platform is pinned to `espressif32@~6.9.0` in `platformio.ini` on purpose: the newer Arduino 3.x core breaks TFT_eSPI (`HSPI_HOST` not declared). Don't unpin it.
2. **Run `tests/host/run.sh`.** It needs only `g++`, tests the config parser, overlay helpers and marquee math, and should print `all host tests passed`.
3. **Run `./tools/setup_wizard.sh`** (needs `curl`, `jq`, `openssl`). It writes `.env` with `SPOTIFY_CLIENT_ID`, `SPOTIFY_REFRESH_TOKEN`, `WIFI_SSID`, `WIFI_PASSWORD`. Check its "done when" in ticket 02 for real: re-run it and confirm saved values survive, and that the final test call works.
   - It uses the PKCE login flow, so no client secret.
   - The redirect URI is `http://127.0.0.1:8888/callback`. I believe Spotify rejects `localhost`. If the dashboard rejects this address, change `REDIRECT_URI` and `REDIRECT_ENC` at the top of the stages section.
   - The Spotify dashboard wording in the wizard steps is from memory, so fix any step that doesn't match.
4. **When the board arrives**, do ticket 01 first (flash it, check colors; add the TFT_eSPI inversion flag if they're wrong), then `pio run -t upload` for the real firmware.

## How it fits together

- `tools/env_flags.py` runs before each build. It reads `.env` and writes `include/jam_secrets.h` (gitignored) with the four values as C strings. It generates a header, not `-D` flags, because passwords containing `$` or `&` got mangled by the shell. The header and `.env` are never committed.
- `src/spotify.*`: refreshes the access token a minute before expiry (and on a 401), polls `currently-playing` every 3 s with a filtered JSON parse, and saves a rotated refresh token to flash (`Preferences`, namespace `jam`, key `rt`). It uses `setInsecure()` TLS, so there's no certificate checking. That's fine for a personal desk device.
- `src/config.*`: parses `/jam.conf` from the SD card. Format:
  ```
  # comment
  default = idle.gif
  dim_after_minutes = 5
  37i9dQZF1DXcBWIGoYBM5M = chill.gif     # playlist ID or spotify:playlist:ID
  ```
  A bad file gives a one-line error with the line number and never crashes. `gifForContext()` returns the default for albums, unmapped playlists and an empty context. Nothing calls it from `main.cpp` yet.
- `src/overlay.*`: `truncateToWidth`, `progressWidth`, `marqueeOffset`. All are pure and host-tested.
- `src/main.cpp`: connects WiFi, polls Spotify, draws the title, artist and progress bar. Long title or artist text scrolls left in a loop (it holds 1.5 s, then scrolls at 40 px/s) using an off-screen sprite so it doesn't flicker.

## Known risks (all unverified on hardware)

- **Scrolling stutters during polls.** The HTTP poll blocks the loop for up to a few seconds, so the marquee freezes then. If it looks bad, move polling to a second FreeRTOS task.
- **Memory.** The scroll sprite is about 17 KB. If allocation fails the code falls back to cutting with `...`. Watch this once GIF playback (#04) also takes RAM.
- **Flash is 78% full** with no GIF code. The partition table may need a bigger app slot.
- **Algorithmic playlists.** Spotify may omit `context` for them. Ticket 03 asks you to check what `context.uri` returns for a playlist and record it in that file. The code already falls back to the default GIF.
- **TFT_eSPI touch.** The build prints a `TOUCH_CS not defined` warning, which is harmless until ticket 06.

## Next work after the board is flashing

04 (GIF from SD, using `tools/gif_prep.py`), then wire `gifForContext()` into it for 05, then 06 touch, 07 BOOT button, 08 idle and dim, 10 case. `PARTS.md` has the shopping list. The board listings I found are on Amazon (DIYmall and Geekstory ESP32-2432S028R). Check the title says S028R, and note that a newer USB-C revision may have different pins.

## Gotchas for the next Claude session

- GitHub: use the `juliajakob370` account only. See `/Users/juliajakob/Code/CLAUDE.md` if it exists on the other machine, and check `gh`'s `user:` line before using `gh`. `git push` over SSH is fine.
- Don't commit `.env` or `include/jam_secrets.h`.
