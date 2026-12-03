#pragma once
#include <cstdint>
#include <functional>
#include <string>

// Shorten `text` with "..." until measure(text) fits in maxWidth pixels.
// `measure` returns the pixel width of a string in the font being used.
std::string truncateToWidth(const std::string& text, int maxWidth,
                            const std::function<int(const std::string&)>& measure);

// Filled width of a progress bar, clamped to [0, barWidth].
int progressWidth(uint32_t progressMs, uint32_t durationMs, int barWidth);

// Horizontal scroll offset (pixels) for text wider than its view. Holds at 0
// for pauseMs, scrolls left at pxPerSec, then loops: the text re-enters after
// a gap of gapPx. Returns 0 when the text already fits.
int marqueeOffset(uint32_t elapsedMs, int textWidth, int viewWidth,
                  int gapPx = 40, int pxPerSec = 40, uint32_t pauseMs = 1500);
