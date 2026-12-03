#include "overlay.h"

std::string truncateToWidth(const std::string& text, int maxWidth,
                            const std::function<int(const std::string&)>& measure) {
  if (measure(text) <= maxWidth) return text;
  std::string s = text;
  while (!s.empty()) {
    s.pop_back();
    while (!s.empty() && s.back() == ' ') s.pop_back();
    if (measure(s + "...") <= maxWidth) return s + "...";
  }
  return "...";
}

int progressWidth(uint32_t progressMs, uint32_t durationMs, int barWidth) {
  if (durationMs == 0 || barWidth <= 0) return 0;
  if (progressMs >= durationMs) return barWidth;
  return static_cast<int>((static_cast<uint64_t>(progressMs) * barWidth) / durationMs);
}

int marqueeOffset(uint32_t elapsedMs, int textWidth, int viewWidth,
                  int gapPx, int pxPerSec, uint32_t pauseMs) {
  if (textWidth <= viewWidth || pxPerSec <= 0) return 0;
  uint32_t period = static_cast<uint32_t>(textWidth + gapPx);
  uint32_t travelMs = period * 1000UL / pxPerSec;
  uint32_t t = elapsedMs % (pauseMs + travelMs);
  if (t < pauseMs) return 0;
  return static_cast<int>((t - pauseMs) * pxPerSec / 1000UL);
}
