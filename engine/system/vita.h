// The VPK belongs to app0. The game and every file that survives its replacement live on ux0.
#pragma once

namespace beyond {
inline constexpr char kVitaFolder[] = "ux0:data/dungeons-of-infinity-and-beyond";
inline constexpr int kVitaHeapMiB = 192;
#if defined(__vita__)
void begin_vita();
void end_vita();
void vita_events();
#endif
}  // namespace beyond
