#pragma once

// XIDInterf uses the selected save's NbMap, not the gallery's high-water mark.
// Plain Rock 1-4 = 12, Doc Johansson = 13, Canyon 1-3 = 14.
namespace StoryProgress {
enum class Card { Closed, XIII, XVII };
// Gallery chapter indices are zero-based. Only reconcile the transition
// where the native menu can still describe a previous manual checkpoint.
constexpr int storyMap(int native, int current) {
    return native >= 12 && native <= 17 && current >= 11 && current <= 16
        ? current + 1 : native;
}
// Zero-based ImageNb is the animation step, not the texture index.
// Page 3 ends with the ambulance. Page 4 reveals 4,1,2,3,7,8,6,5.
constexpr int lastStep(int page, int map) {
    if (page == 3 && (map == 12 || map == 13)) return 6;
    if (page == 4) {
        if (map == 14 || map == 15) return 0; // XX, before the flight
        if (map == 16) return 3;              // flight and SPADS arrival
        if (map == 17) return 5;              // briefing
    }
    return -1; // keep native playback and page transitions
}
constexpr bool kimKnown(int map) { return map >= 12; }
constexpr bool replacementKnown(int map) { return map >= 12; }
constexpr Card select(int map, int key, bool xiii, bool xvii) {
    if (key == 'X' || ((key == 1 || key == 13) && xiii)) return Card::XIII;
    if (kimKnown(map) && (key == 'K' || ((key == 1 || key == 13) && xvii))) return Card::XVII;
    return Card::Closed;
}
}
