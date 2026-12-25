#pragma once

// XIDInterf uses the selected save's NbMap, not the gallery's high-water mark.
// Plain Rock 1-4 = 12, Doc Johansson = 13, Canyon 1-3 = 14.
namespace StoryProgress {
enum class Card { Closed, I, II, III, IV, V, VI, VII, VIII, IX, X, XI, XII, XIII, XIV, XV, XVI, XVII, XVIII, XIX, XX, VeiledI };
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
constexpr bool replacementKnown(int map) { return map >= 12; }
constexpr int count = static_cast<int>(Card::XX);
constexpr Card at(int i) {
    return i >= 0 && i < count ? static_cast<Card>(i+1) : Card::Closed;
}
constexpr int index(Card card) { return card == Card::VeiledI ? 0 : static_cast<int>(card)-1; }
constexpr Card shortcut(int key) {
    switch (key) {
    case 'X': return Card::XIII;
    case 'K': return Card::XVII;
    case 'M': return Card::XI;
    case 'J': return Card::XX;
    default: return Card::Closed;
    }
}
// The native buttons occupy the top 64 units of each 82-unit card.
constexpr Card hit(float x, float y) {
    for (int i=0; i<count; ++i) {
        const int left=178+77*(i%5), top=44+100*(i/5);
        if (x>=left && x<left+63 && y>=top && y<top+82) return at(i);
    }
    return Card::Closed;
}
struct File {
    const char *portrait, *title, *name, *first, *second, *third, *hint;
};
inline constexpr File files[] = {
    {"xteteI", "DOSSIER   /   I", "Walter Sheridan", "Senator and brother of", "the slain president.", "He led the Twenty.", "Dossier"},
    {"xteteII", "DOSSIER   /   II", "Calvin Wax", "The defense secretary", "was to give the signal", "for the coup.", "Dossier"},
    {"xteteIII", "DOSSIER   /   III", "Gen. William Standwell", "The chief of staff had", "Carrington arrested and", "held at Emerald.", "Dossier"},
    {"xteteIV", "DOSSIER   /   IV", "Philip Gillepsie", "As interior secretary,", "he gave the Twenty a", "seat in the cabinet.", "Dossier"},
    {"xteteV", "DOSSIER   /   V", "Sen. Clayton Willard", "He met Winslow at a", "hotel. His estate hid", "the Sanctuary.", "Dossier"},
    {"xteteVI", "DOSSIER   /   VI", "Judge Irving Allenby", "He led the inquiry into", "Sheridan's murder while", "serving the Twenty.", "Dossier"},
    {"xteteVII", "DOSSIER   /   VII", "Adm. Franklin Edelbright", "He commanded the USS", "Patriot, the submarine", "XIII boarded in secret.", "Dossier"},
    {"xteteVIII", "DOSSIER   /   VIII", "Dean Harrison", "A congressman in the", "plot. Willard was his", "ally in the Senate.", "Dossier"},
    {"xteteIX", "DOSSIER   /   IX", "Jasper Winslow", "His bank held XIII's", "safe deposit box. He", "met Willard at a hotel.", "Dossier"},
    {"xteteX", "DOSSIER   /   X", "Orville Midsummer", "His newspaper holdings", "put several press groups", "in the hands of the XX.", "Dossier"},
    {"xteteXI", "DOSSIER   /   XI", "Col. Seymour D. McCall", "He commanded the SPADS", "and passed orders from", "the plotters to Rowland.", "Dossier [M]"},
    {"xteteXII", "DOSSIER   /   XII", "Lloyd Jennings", "White House adviser.", "His post put him close", "to the president.", "Dossier"},
    {"xteteXIII", "DOSSIER   /   XIII", "Steve Rowland", "The original XIII is dead.", "Another man has taken", "his place as XIII.", "Dossier [X]"},
    {"xteteXIV", "DOSSIER   /   XIV", "Harriet Traymore", "She ran Federal Steel", "Corporation, one of the", "firms led by the Twenty.", "Dossier"},
    {"xteteXV", "DOSSIER   /   XV", "Jack Dickinson", "He headed the American", "Legion, an organization", "for military veterans.", "Dossier"},
    {"xteteXVI", "DOSSIER   /   XVI", "Col. Norman Ryder", "Ryder served in the", "National Guard, McCall", "in the SPADS.", "Dossier"},
    {"teteXVII", "DOSSIER   /   XVII", "Kim Rowland", "Steve Rowland's widow.", "Her number in the", "conspiracy is XVII.", "Dossier [K]"},
    {"xteteXVIII", "DOSSIER   /   XVIII", "Edwin Rauschenberg", "He ran CBN. The Twenty", "had a foothold in TV", "as well as the press.", "Dossier"},
    {"xteteXIX", "DOSSIER   /   XIX", "Elly Sheperd", "The Twenty reached the", "Defense Department via", "its director general.", "Dossier"},
    {"xteteXX", "DOSSIER   /   XX", "Dr. Edward W. Johansson", "Plain Rock's chief doctor", "used a serum to probe", "XIII's lost memories.", "Dossier [J]"},
};
inline constexpr File veiled = {"xteteIfloue", "DOSSIER   /   I", "Identity concealed",
    "At the Sanctuary, Wax", "claimed only he knew", "the leader's identity.", "Dossier"};
static_assert(sizeof(files)/sizeof(files[0]) == count);
}
