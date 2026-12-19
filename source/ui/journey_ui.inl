// v2.4 pages: chapter selection, trophy dossier, replay completion, the
// nine entry pause list, trophy notifications, certificate, profile rename
// and the sealed message. Drawn in the authored 640x480 space with the
// menu's own box and text primitives, like the settings page.

enum class JPage { None, Locations, Sections, Section, Reader, Trophies, Trophy, Complete, Difficulty,
    Confirm, NewGame, Print, CodeName, Rename, Sealed, Message };

enum JAct : int {
    ActBack = 1, ActContinueReplay, ActTrophies, ActReplay, ActPrint, ActCertificate, ActFile, ActNext,
    ActAgain, ActSelection, ActCampaign, ActYes, ActNo, ActNewClassic, ActNewPlus, ActMessage, ActOk,
    ActPrev, ActMore, ActChapters,
    ActTile = 0x100, ActSection = 0x200, ActPick = 0x300, ActCard = 0x400, ActLink = 0x500, ActDiff = 0x600,
    ActPause = 0x700,
};

struct JHot { Rect r; int act; bool enabled; };

static JPage jPage = JPage::None;
static std::vector<JPage> jStack;
static std::vector<JHot> jHot;
static int jFocus = 0, jCols = 1;
static int jLocation = -1, jChapter = -1, jPick = -1, jTrophy = -1, jTrophyPage = 0, jDiff = 1, jSealed = 0;
static bool jFromPause = false;
static std::string jInput, jMessage, jConfirmText, jRenameFrom, jSelectedProfile;
static std::function<void()> jConfirmYes;
static bool jPrintFull = false;
static ULONGLONG jOpenedAt = 0;
static int jPauseFocus = 1;

static constexpr FColour Yellow{120, 235, 255, 255};
static constexpr FColour Red{40, 40, 200, 255};
static constexpr FColour Paper{205, 228, 240, 255};
static constexpr FColour Bronze{45, 97, 158, 255};
static constexpr FColour Silver{133, 122, 115, 255};
static constexpr FColour Platinum{158, 115, 82, 255};
static constexpr FColour Ink{40, 40, 40, 255};

static FColour JTierColour(Journey::Tier t)
{
    switch (t) {
    case Journey::Tier::Bronze: return Bronze;
    case Journey::Tier::Silver: return Silver;
    case Journey::Tier::Gold: return Gold;
    default: return Platinum;
    }
}

static const char* JTierName(Journey::Tier t)
{
    switch (t) {
    case Journey::Tier::Bronze: return "BRONZE";
    case Journey::Tier::Silver: return "SILVER";
    case Journey::Tier::Gold: return "GOLD";
    default: return "PLATINUM";
    }
}

static void JOpen(JPage page)
{
    if (jPage != JPage::None) jStack.push_back(jPage);
    jPage = page;
    jFocus = 0;
    jOpenedAt = GetTickCount64();
}

static void JClose()
{
    if (jStack.empty()) { jPage = JPage::None; return; }
    jPage = jStack.back();
    jStack.pop_back();
    jFocus = 0;
}

static void JCloseAll()
{
    jStack.clear();
    jPage = JPage::None;
}

static void JShowMessage(const std::string& text)
{
    jMessage = text;
    JOpen(JPage::Message);
}

static void JConfirm(const std::string& text, std::function<void()> yes)
{
    jConfirmText = text;
    jConfirmYes = std::move(yes);
    JOpen(JPage::Confirm);
}

static void JOpenComplete()
{
    jChapter = js.chapter;
    jStack.clear();
    jPage = JPage::None;
    JOpen(JPage::Complete);
}

// Authored-space word wrap; returns the y below the paragraph.
static float JWrap(const Draw& d, float x, float y, float w, const std::string& text, FColour colour, float lead = 17)
{
    std::string line, word;
    auto width = [&](const std::string& s) { float fw = 0, fh = 0; Measure(d.pCanvas, s.c_str(), fw, fh); return fw / d.fRatioX; };
    auto flush = [&] { if (!line.empty()) { Text(d, x, y, line.c_str(), colour); y += lead; line.clear(); } };
    for (size_t i = 0; i <= text.size(); ++i) {
        if (i == text.size() || text[i] == ' ' || text[i] == '\n') {
            const auto candidate = line.empty() ? word : line + " " + word;
            if (!line.empty() && width(candidate) > w) { flush(); line = word; }
            else line = candidate;
            word.clear();
            if (i < text.size() && text[i] == '\n') flush();
        } else word += text[i];
    }
    flush();
    return y;
}

static bool JHotFocused(size_t i) { return static_cast<int>(i) == jFocus; }

static void JButton(const Draw& d, float x, float y, float w, float h, const char* label, int act, bool enabled = true)
{
    const auto i = jHot.size();
    jHot.push_back({{x, y, w, h}, act, enabled});
    Box(d, x, y, w, h, !enabled ? Grey : JHotFocused(i) ? Gold : White);
    Text(d, x + w / 2, y + (h - 14) / 2, label, enabled ? Black : Ink, true);
}

static void JFrame(const Draw& d, const char* title)
{
    Box(d, 28, 28, 592, 432, Navy);
    Box(d, 24, 24, 592, 432, Paper);
    Box(d, 170, 12, 300, 28, Gold);
    Text(d, 320, 18, title, Black, true);
}

static std::string JPercentText(const Journey::Collection& c)
{
    if (!c.total) return "-";
    auto s = std::to_string(c.percent()) + " %";
    if (c.unknown) s += " ?";
    return s;
}

// ---------------------------------------------------------------- chapter selection
static void JDrawLocations(const Draw& d)
{
    const auto& p = JourneyRecord();
    JFrame(d, "CHAPTER SELECTION");
    const auto visible = Journey::VisibleLocations(p);
    if (Journey::Replays::CanContinue(p)) {
        const auto label = std::string("Continue replay: ") +
            Journey::locations[Journey::LocationOf(p.replay.chapter)].name + " (" +
            Journey::difficultyName[p.replay.difficulty] + ")";
        JButton(d, 160, 52, 320, 24, label.c_str(), ActContinueReplay);
    }
    if (visible.empty()) Text(d, 320, 200, "No mission reached in this profile yet.", Ink, true);
    jCols = 5;
    // Tiles join one after another in campaign order (KA-09).
    const auto shown = static_cast<size_t>((GetTickCount64() - jOpenedAt) / 90 + 1);
    const size_t first = jHot.size();
    for (size_t k = 0; k < visible.size() && k < shown; ++k) {
        const int l = visible[k];
        const float x = 44 + (k % 5) * 112, y = 86 + (k / 5) * 112;
        const auto i = jHot.size();
        jHot.push_back({{x, y, 104, 104}, ActTile + l, true});
        const bool focus = JHotFocused(i);
        Box(d, x, y, 104, 104, focus ? Yellow : White);
        Box(d, x, y, 104, 22, Navy);
        Text(d, x + 52, y + 4, Journey::locations[l].name, White, true);
        const auto c = Journey::LocationCollection(p, l);
        Text(d, x + 52, y + 44, JPercentText(c).c_str(), Black, true);
        if (Journey::LocationStory(p, l).done()) { Box(d, x + 6, y + 78, 20, 20, Black); Text(d, x + 16, y + 80, "V", Gold, true); }
        if (Journey::LocationStamp(p, l)) { Box(d, x + 58, y + 76, 42, 22, Red); Text(d, x + 79, y + 79, "100%", White, true); }
    }
    // Narrative box for the focused tile (KA-11).
    if (jFocus >= static_cast<int>(first) && jFocus < static_cast<int>(jHot.size()) && jHot[jFocus].act >= ActTile && jHot[jFocus].act < ActSection) {
        const int l = jHot[jFocus].act - ActTile;
        const auto c = Journey::LocationCollection(p, l);
        const auto s = Journey::LocationStory(p, l);
        Box(d, 44, 318, 552, 74, Yellow);
        auto line = std::string(Journey::locations[l].name) + ":  sections completed " + std::to_string(s.completed) + "/" + std::to_string(s.chapters);
        Text(d, 54, 324, line.c_str(), Black);
        line = "Documents " + std::to_string(c.documentsFound) + "/" + std::to_string(c.documents) +
            "    Skills " + std::to_string(c.skillsFound) + "/" + std::to_string(c.skills) +
            "    Field finds " + std::to_string(c.found) + "/" + std::to_string(c.total);
        Text(d, 54, 344, line.c_str(), Black);
        if (c.unknown) Text(d, 54, 364, (std::to_string(c.unknown) + " not recorded yet").c_str(), Navy);
    }
    JButton(d, 44, 412, 170, 26, "Trophies [T]", ActTrophies);
    JButton(d, 426, 412, 170, 26, "Back [Esc]", ActBack);
}

static void JDrawSections(const Draw& d)
{
    const auto& p = JourneyRecord();
    JFrame(d, Journey::locations[jLocation].name);
    jCols = 1;
    float y = 60;
    int part = 1;
    for (int c = Journey::locations[jLocation].first; c <= Journey::locations[jLocation].last; ++c, ++part) {
        if (!Journey::ChapterVisible(p, c)) continue;  // unreached sections stay hidden (KA-16)
        const auto i = jHot.size();
        jHot.push_back({{44, y, 552, 34}, ActSection + c, true});
        Box(d, 44, y, 552, 34, JHotFocused(i) ? Yellow : White);
        Text(d, 56, y + 9, ("Part " + std::to_string(part)).c_str(), Black);
        const auto col = Journey::ChapterCollection(p, c);
        Text(d, 200, y + 9, (col.total ? std::to_string(col.found) + "/" + std::to_string(col.total) + "   " + JPercentText(col) : std::string("nothing to collect")).c_str(), Black);
        if (p.has(c, ProfileStore::Completed)) Text(d, 380, y + 9, "V", Navy);
        if (Journey::ChapterStamp(p, c)) { Box(d, 398, y + 6, 44, 22, Red); Text(d, 420, y + 9, "100%", White, true); }
        if (p.best[c].clean >= 0) Text(d, 452, y + 9, "No cheats", Navy);
        if (Journey::SRankVisible(p, c)) { Box(d, 536, y + 6, 54, 22, Black); Text(d, 563, y + 9, "S-Rank", Gold, true); }
        y += 40;
    }
    JButton(d, 426, 412, 170, 26, "Back [Esc]", ActBack);
}

static void JDrawSection(const Draw& d)
{
    const auto& p = JourneyRecord();
    const int c = jChapter;
    JFrame(d, (std::string(Journey::locations[Journey::LocationOf(c)].name) + " - " + Campaign::maps[c].name).c_str());
    jCols = 1;
    float y = 56;
    const bool unknownHere = p.has(c, ProfileStore::Unrecorded);
    // Documents and skill manuals; missing ones show type and status only (KA-08).
    for (int i = 0; i < Journey::pickCount; ++i) {
        if (Journey::picks[i].chapter != c) continue;
        const bool found = p.hasPick(i);
        const auto kind = Journey::picks[i].kind == Journey::Kind::Document ? "Document" : "Skill manual";
        std::string label = found ? Journey::PickTitle(i) : std::string(kind) + (unknownHere ? " - not recorded" : " - not found");
        const auto h = jHot.size();
        jHot.push_back({{44, y, 360, 24}, ActPick + i, found});
        Box(d, 44, y, 360, 24, !found ? White : JHotFocused(h) ? Yellow : Ivory);
        Text(d, 52, y + 5, label.c_str(), found ? Black : Ink);
        y += 28;
    }
    if (y == 56) { Text(d, 52, y, "Nothing to collect in this section.", Ink); y += 24; }
    // Skills this section teaches, by name once owned.
    float sy = 56;
    for (int s = 0; s < Journey::SkillCount; ++s) {
        bool here = false;
        for (auto& pk : Journey::picks) here |= pk.chapter == c && pk.skill == s;
        if (!here) continue;
        Box(d, 420, sy, 176, 24, p.hasSkill(s) ? Gold : White);
        Text(d, 428, sy + 5, p.hasSkill(s) ? Journey::skillName[s] : "Skill - locked", Black);
        sy += 28;
    }
    // Challenges of this section that the dossier already reveals (KA-43).
    y = (std::max)(y, sy) + 8;
    for (int t = 0; t < Journey::trophyCount; ++t) {
        if (Journey::trophies[t].chapter != c) continue;
        const auto shown = Journey::TrophyShown(p, t);
        if (shown == Journey::Shown::Hidden || shown == Journey::Shown::Redacted) continue;
        const auto h = jHot.size();
        jHot.push_back({{44, y, 552, 24}, ActCard + t, true});
        Box(d, 44, y, 552, 24, JHotFocused(h) ? Yellow : White);
        Text(d, 52, y + 5, (std::string(shown == Journey::Shown::Earned ? "Trophy: " : "Challenge: ") + Journey::trophies[t].title).c_str(), Black);
        y += 28;
    }
    JButton(d, 44, 412, 220, 26, "Replay this section", ActReplay);
    JButton(d, 426, 412, 170, 26, "Back [Esc]", ActBack);
}

static void JDrawReader(const Draw& d)
{
    JFrame(d, "DOCUMENT");
    Box(d, 60, 60, 520, 330, Ivory);
    Text(d, 320, 76, Journey::PickTitle(jPick).c_str(), Black, true);
    const auto& pk = Journey::picks[jPick];
    std::string body = pk.kind == Journey::Kind::SkillDocument
        ? std::string("This manual teaches ") + Journey::skillName[pk.skill] + ". The skill stays with this profile in every chapter replay."
        : std::string("Recovered at ") + Journey::locations[Journey::LocationOf(pk.chapter)].name +
          ". The complete file is pinned to the Conspiracy board.";
    JWrap(d, 80, 110, 480, body, Black);
    JButton(d, 426, 412, 170, 26, "Back [Esc]", ActBack);
}

static void JDrawDifficulty(const Draw& d)
{
    JFrame(d, "DIFFICULTY");
    Text(d, 320, 70, "Choose the difficulty of this replay.", Black, true);
    Text(d, 320, 92, "The campaign keeps its own setting.", Ink, true);
    jCols = 1;
    for (int i = 0; i < Journey::difficultyCount; ++i)
        JButton(d, 220, 130 + i * 40, 200, 30, Journey::difficultyName[i], ActDiff + i);
    JButton(d, 426, 412, 170, 26, "Back [Esc]", ActBack);
}

static void JDrawComplete(const Draw& d)
{
    const auto& p = JourneyRecord();
    JFrame(d, "SECTION COMPLETE");
    const int c = jChapter;
    Text(d, 320, 60, (std::string(Journey::locations[Journey::LocationOf(c)].name) + " - " + Campaign::maps[c].name).c_str(), Black, true);
    const auto col = Journey::ChapterCollection(p, c);
    Text(d, 320, 90, ("Collection " + std::to_string(col.found) + "/" + std::to_string(col.total) + "   " + JPercentText(col)).c_str(), Black, true);
    float y = 124;
    for (auto i : js.replayRun.newPicks(p)) {   // only this replay's new finds (KA-15)
        Box(d, 170, y, 300, 24, Yellow);
        Text(d, 320, y + 5, ("NEW: " + Journey::PickTitle(i)).c_str(), Black, true);
        y += 30;
    }
    const auto exits = Journey::Replays::ExitsAfter(p, c);
    jCols = 1;
    JButton(d, 200, 280, 240, 26, "Play next section", ActNext, exits.next >= 0);
    JButton(d, 200, 312, 240, 26, "Replay section", ActAgain);
    JButton(d, 200, 344, 240, 26, "Chapter selection", ActSelection);
    JButton(d, 200, 376, 240, 26, "Return to campaign", ActCampaign);
}

static void JDrawConfirm(const Draw& d)
{
    Box(d, 120, 160, 400, 150, Navy);
    Box(d, 116, 156, 400, 150, Ivory);
    JWrap(d, 136, 176, 360, jConfirmText, Black);
    jCols = 2;
    JButton(d, 150, 262, 150, 28, "Yes", ActYes);
    JButton(d, 336, 262, 150, 28, "No", ActNo);
}

static void JDrawMessage(const Draw& d)
{
    Box(d, 120, 160, 400, 150, Navy);
    Box(d, 116, 156, 400, 150, Ivory);
    JWrap(d, 136, 176, 360, jMessage, Black);
    JButton(d, 245, 262, 150, 28, "OK", ActOk);
}

static void JDrawNewGame(const Draw& d)
{
    Box(d, 120, 150, 400, 170, Navy);
    Box(d, 116, 146, 400, 170, Ivory);
    Text(d, 316, 160, "START A NEW CAMPAIGN", Black, true);
    jCols = 1;
    JButton(d, 196, 192, 240, 28, "New Game", ActNewClassic);
    JButton(d, 196, 226, 240, 28, "New Game+", ActNewPlus);
    Text(d, 316, 262, "New Game+ starts with every skill of this profile.", Ink, true);
    JButton(d, 246, 284, 140, 24, "Back [Esc]", ActBack);
}

// ---------------------------------------------------------------- trophy dossier
static void JDrawCard(const Draw& d, int t, float x, float y, bool focus)
{
    const auto& p = JourneyRecord();
    const auto shown = Journey::TrophyShown(p, t);
    const auto& tr = Journey::trophies[t];
    Box(d, x, y, 176, 150, focus ? Yellow : Paper);
    if (shown == Journey::Shown::Redacted) {
        // Blacked out: neither title, picture nor note (KA-36).
        Box(d, x + 10, y + 12, 156, 80, Black);
        Box(d, x + 10, y + 104, 156, 12, Black);
        Box(d, x + 10, y + 124, 110, 12, Black);
        Box(d, x + 46, y + 40, 84, 24, Red);
        Text(d, x + 88, y + 44, "GEHEIM", White, true);
        return;
    }
    const bool earned = shown == Journey::Shown::Earned;
    // Black-and-white sketch until earned, then coloured with its stamp (KA-35).
    Box(d, x + 10, y + 12, 156, 80, earned ? JTierColour(tr.tier) : White);
    Text(d, x + 88, y + 40, "XIII", earned ? White : Grey, true);
    Text(d, x + 88, y + 100, tr.title, Black, true);
    if (earned) {
        Box(d, x + 104, y + 120, 66, 20, JTierColour(tr.tier));
        Text(d, x + 137, y + 122, JTierName(tr.tier), White, true);
    } else {
        const auto a = Journey::TrophyAmount(p, t);
        Box(d, x + 10, y + 126, 150, 8, White);
        if (a.need) Box(d, x + 10, y + 126, 150.0f * (std::min<std::uint64_t>)(a.have, a.need) / a.need, 8, Navy);
    }
}

static std::vector<int> JTrophyList()
{
    std::vector<int> out;
    for (int t = 0; t < Journey::trophyCount; ++t)
        if (Journey::TrophyShown(JourneyRecord(), t) != Journey::Shown::Hidden) out.push_back(t);
    return out;
}

static void JDrawTrophies(const Draw& d)
{
    const auto& p = JourneyRecord();
    JFrame(d, "TROPHIES");
    const auto overall = Journey::OverallProgress(p).percent();
    Text(d, 44, 48, ("Overall progress " + std::to_string(overall) + " %").c_str(), Black);
    Text(d, 596, 48, ("Trophies " + Journey::TrophyCounter(p)).c_str(), Black);
    const auto list = JTrophyList();
    const int pages = (std::max)(1, static_cast<int>((list.size() + 5) / 6));
    jTrophyPage = std::clamp(jTrophyPage, 0, pages - 1);
    jCols = 3;
    for (int k = 0; k < 6; ++k) {
        const size_t at = jTrophyPage * 6 + k;
        if (at >= list.size()) break;
        const float x = 44 + (k % 3) * 188, y = 72 + (k / 3) * 160;
        const auto i = jHot.size();
        jHot.push_back({{x, y, 176, 150}, ActCard + list[at], true});
        JDrawCard(d, list[at], x, y, JHotFocused(i));
    }
    if (overall == 100) { Box(d, 360, 30, 220, 22, Gold); Text(d, 470, 33, "MISSION ACCOMPLISHED", Black, true); }
    JButton(d, 44, 412, 90, 26, "< Page", ActPrev, jTrophyPage > 0);
    JButton(d, 140, 412, 90, 26, "Page >", ActMore, jTrophyPage + 1 < pages);
    JButton(d, 236, 412, 180, 26, "Print certificate [P]", ActPrint);
    if (p.flags.count("sealed.opened")) JButton(d, 422, 386, 174, 22, "Carrington's message", ActMessage);
    JButton(d, 422, 412, 174, 26, "Back [Esc]", ActBack);
    Text(d, 320, 392, ("Page " + std::to_string(jTrophyPage + 1) + "/" + std::to_string(pages)).c_str(), Ink, true);
}

static void JDrawTrophy(const Draw& d)
{
    const auto& p = JourneyRecord();
    const auto& tr = Journey::trophies[jTrophy];
    const auto shown = Journey::TrophyShown(p, jTrophy);
    JFrame(d, "DOSSIER ENTRY");
    JDrawCard(d, jTrophy, 52, 60, false);
    if (shown == Journey::Shown::Redacted) {
        JButton(d, 426, 412, 170, 26, "Back [Esc]", ActBack);
        return;
    }
    Text(d, 250, 64, tr.title, Black);
    float y = JWrap(d, 250, 92, 340, tr.task, Black);
    const auto a = Journey::TrophyAmount(p, jTrophy);
    Box(d, 250, y + 8, 300, 12, White);
    if (a.need) Box(d, 250, y + 8, 300.0f * (std::min<std::uint64_t>)(a.have, a.need) / a.need, 12, Navy);
    Text(d, 560, y + 6, (std::to_string((std::min)(a.have, a.need)) + "/" + std::to_string(a.need)).c_str(), Black);
    y += 34;
    if (shown == Journey::Shown::Earned) {
        const auto date = p.trophies.at(tr.id);
        if (date) Text(d, 250, y, ("Awarded " + Journey::Certificate::Date(date)).c_str(), Navy);
        else { Box(d, 250, y, 300, 22, Red); Text(d, 400, y + 3, "AUS BESTANDSAKTE \xDC" "BERNOMMEN", White, true); }
        y += 30;
    }
    // A location-bound task links to the sections reached there (KA-43).
    jCols = 1;
    if (tr.chapter >= 0) {
        const int l = Journey::LocationOf(tr.chapter);
        for (int c = Journey::locations[l].first; c <= Journey::locations[l].last; ++c)
            if (Journey::ChapterVisible(p, c)) {
                JButton(d, 250, y, 300, 24, (std::string("Go to ") + Journey::locations[l].name + " - " + Campaign::maps[c].name).c_str(), ActLink + c);
                y += 28;
            }
    }
    JButton(d, 426, 412, 170, 26, "Back [Esc]", ActBack);
}

// ---------------------------------------------------------------- certificate
static void JDrawPrint(const Draw& d)
{
    JFrame(d, "PRINT CERTIFICATE");
    jCols = 1;
    JButton(d, 190, 140, 260, 32, "Certificate of performance", ActCertificate);
    JButton(d, 190, 186, 260, 32, "Complete personnel file", ActFile);
    JButton(d, 426, 412, 170, 26, "Back [Esc]", ActBack);
}

static void JDrawCodeName(const Draw& d, bool rename)
{
    JFrame(d, rename ? "RENAME PROFILE" : "SPADS PERSONNEL FORM");
    Box(d, 80, 80, 480, 230, Ivory);
    Text(d, 100, 100, rename ? "NEW PROFILE NAME:" : "CODE NAME:", Black);
    Box(d, 260, 96, 280, 24, White);
    const bool blink = (GetTickCount64() / 500) % 2;
    Text(d, 268, 100, (jInput + (blink ? "_" : "")).c_str(), Black);
    if (!rename) {
        Text(d, 100, 140, "SERVICE NO.:", Black);
        Text(d, 268, 140, "XIII", Black);
        Text(d, 100, 170, "ISSUED:", Black);
        Text(d, 268, 170, Journey::Certificate::Date(JToday()).c_str(), Black);
    } else {
        Text(d, 100, 140, ("Current name: " + jRenameFrom).c_str(), Ink);
    }
    jCols = 2;
    JButton(d, 150, 262, 150, 28, rename ? "Rename [Enter]" : "Create [Enter]", ActYes, !jInput.empty());
    JButton(d, 340, 262, 150, 28, "Cancel [Esc]", ActNo);
}

static std::filesystem::path JDocuments()
{
    wchar_t buffer[MAX_PATH]{};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, 0, buffer))) return buffer;
    return std::filesystem::path(JourneySave()).parent_path();
}

// The code name never renames the profile (KA-46).
static void JCreateCertificate()
{
    std::string safe;
    for (char c : jInput) safe += (std::isalnum(static_cast<unsigned char>(c)) || c == ' ' || c == '-' || c == '_') ? c : '_';
    const auto pdf = Journey::Certificate::Build(JourneyRecord(), jInput, JToday(), jPrintFull);
    const auto file = JDocuments() / ((jPrintFull ? "XIII SPADS Personnel File - " : "XIII SPADS Certificate - ") + safe + ".pdf");
    const auto temp = file.wstring() + L".tmp";
    bool ok = false;
    {
        std::ofstream out(temp, std::ios::binary);
        ok = static_cast<bool>(out << pdf);
    }
    ok = ok && MoveFileExW(temp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    JClose();
    if (!ok) { JShowMessage("The certificate could not be saved."); return; }
    JLog("Journey: certificate %s", file.string().c_str());
    ShellExecuteW(nullptr, L"open", file.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    JShowMessage("Saved to your Documents folder: " + file.filename().string());
}

// ---------------------------------------------------------------- sealed message
static constexpr const char* jSealedPanels[][2] = {
    {"TOP SECRET", "FOR THE EYES OF AGENT XIII ONLY. Break the seal."},
    {"MAJOR JONES", "Every file, every mission, every trick in the book. I have trained a lot of agents, XIII. You are the one I will remember."},
    {"GENERAL CARRINGTON", "The Conspiracy is finished because of you. This country will never know your name. I do."},
    {"GENERAL CARRINGTON", "Consider this my personal thanks. And Jones' - she insisted on signing too."},
    {"", ""},
};

static void JDrawSealed(const Draw& d)
{
    Box(d, 0, 0, 640, 480, Black);
    const int n = static_cast<int>(std::size(jSealedPanels));
    jSealed = std::clamp(jSealed, 0, n - 1);
    const auto fade = (std::min<ULONGLONG>)(GetTickCount64() - jOpenedAt, 400) / 400.0f;
    if (jSealed == n - 1) {
        Box(d, 220, 120 + 40 * (1 - fade), 200, 200, Gold);
        Text(d, 320, 200, "XIII", Black, true);
        Text(d, 320, 340, "MISSION ACCOMPLISHED", Gold, true);
    } else {
        Box(d, 80, 110, 480, 220, Paper);
        Box(d, 80, 110, 480, 30, Yellow);
        Text(d, 320, 116, jSealedPanels[jSealed][0], Black, true);
        JWrap(d, 100, 160, 440, jSealedPanels[jSealed][1], Black, 20);
    }
    JButton(d, 245, 420, 150, 26, jSealed == n - 1 ? "Close" : "Next", ActOk);
}

// ---------------------------------------------------------------- notifications
static ULONGLONG jNoticeAt = 0;

// Top right, about four seconds each, one after another, held back while a
// cinematic frame is up (KA-37).
static void JDrawNotices(const Draw& d, void* level)
{
    if (jNotices.empty()) return;
    if (!MongooseFixSettings.GetInt(PREF_TROPHYPOPUPS)) { jNotices.clear(); return; }
    if (level && JBool(level, "bCineFrame")) { jNoticeAt = 0; return; }
    const auto now = GetTickCount64();
    if (!jNoticeAt) {
        jNoticeAt = now;
        const auto& n = jNotices.front();
        if (MongooseFixSettings.GetInt(PREF_TROPHYSOUND)) {
            const auto tier = n.trophy >= 0 ? Journey::trophies[n.trophy].tier : Journey::Tier::Silver;
            PlaySound(d.pCanvas, tier == Journey::Tier::Bronze ? szSoundCursor : tier == Journey::Tier::Silver ? szSoundAccept : szSoundCancel);
        }
    }
    const float t = (now - jNoticeAt) / 1000.0f;
    if (t > 4.3f) { jNotices.pop_front(); jNoticeAt = 0; return; }
    const float slide = t < 0.3f ? 1 - t / 0.3f : t > 4.0f ? (t - 4.0f) / 0.3f : 0;
    const float x = 404 + slide * 240, y = 16;
    const auto& n = jNotices.front();
    if (n.trophy >= 0) {
        const auto& tr = Journey::trophies[n.trophy];
        const bool special = n.trophy == Journey::platinumIndex || n.trophy == Journey::secretIndex;
        const bool pulse = special && static_cast<int>(t * 6) % 2;
        Box(d, x, y, 220, 64, pulse ? Gold : Paper);
        Box(d, x + 6, y + 6, 52, 52, JTierColour(tr.tier));
        Text(d, x + 32, y + 24, "XIII", White, true);
        Text(d, x + 66, y + 8, "TROPHY", Navy);
        Text(d, x + 66, y + 26, tr.title, Black);
        // The stamp lands a moment later.
        if (t > 0.5f) { Box(d, x + 150, y + 42, 64, 18, JTierColour(tr.tier)); Text(d, x + 182, y + 43, JTierName(tr.tier), White, true); }
    } else if (n.retro) {
        Box(d, x, y, 220, 64, Paper);
        Text(d, x + 110, y + 8, "FILE TAKEN OVER", Navy, true);
        Text(d, x + 110, y + 28, (std::to_string(n.retro) + " trophies from your record").c_str(), Black, true);
    } else {
        Box(d, x, y, 220, 64, Yellow);
        JWrap(d, x + 8, y + 6, 204, n.text, Black, 15);
    }
}

// ---------------------------------------------------------------- pause list
static constexpr const char* jPauseLabels[] = {"Save game", "Return to game", "Chapter selection", "Trophies",
    "Controls", "Skills", "Mongoose Fix Settings", "Retry", "Main menu"};
// Native button of each entry, nullptr for the plugin's own pages (KA-30).
static constexpr const char* jPauseNative[] = {"SaveBtn", "ReturnBtn", nullptr, nullptr, "ControlsBtn",
    "CompetencesBtn", nullptr, "RestartBtn", "QuitBtn"};
static constexpr int jPauseCount = static_cast<int>(std::size(jPauseLabels));

static void* JActivePage(void* root)
{
    return JGet<void*>(root, "ActivePage");
}

static void JHideNativePause(void* page)
{
    for (auto name : {"SaveBtn", "ReturnBtn", "ControlsBtn", "CompetencesBtn", "ItemBtn", "RestartBtn", "QuitBtn"})
        if (auto b = JGet<void*>(page, name)) SetBool(b, "bVisible", false);
}

static bool JNative(void* page, const char* button)
{
    auto b = JGet<void*>(page, button);
    uint32_t handled = 0;
    return b && JCall(page, "InternalOnClick", {{"Sender", &b, 4}}, &handled, 4);
}

static Rect JPauseRow(int i) { return {214, 118.0f + i * 32, 212, 28}; }

static void JDrawPause(const Draw& d, void* root, float mx, float my)
{
    auto page = JActivePage(root);
    JHideNativePause(page);
    Box(d, 206, 110, 228, jPauseCount * 32 + 12, Navy);
    for (int i = 0; i < jPauseCount; ++i) {
        const auto r = JPauseRow(i);
        if (!bPadInput && Inside(Authored(d, r.fX, r.fY, r.fW, r.fH), mx, my) && bMouseMoved && jPauseFocus != i) {
            jPauseFocus = i;
            PlaySound(d.pCanvas, szSoundCursor);
        }
        Box(d, r.fX, r.fY, r.fW, r.fH, i == jPauseFocus ? Gold : White);
        Text(d, r.fX + r.fW / 2, r.fY + 6, jPauseLabels[i], Black, true);
    }
}

static void OpenSettingsPage(void* pRoot);

static void JPauseActivate(void* canvas, void* root, int i)
{
    PlaySound(canvas, szSoundAccept);
    auto page = JActivePage(root);
    if (jPauseNative[i]) { JNative(page, jPauseNative[i]); return; }
    jFromPause = true;
    if (i == 2) { jStack.clear(); jPage = JPage::None; JOpen(JPage::Locations); }
    else if (i == 3) { jStack.clear(); jPage = JPage::None; JOpen(JPage::Trophies); }
    else if (i == 6) OpenSettingsPage(root);
}

static bool JPauseKey(void* canvas, void* root, int key, float mx, float my)
{
    switch (key) {
    case 0x26: jPauseFocus = (jPauseFocus + jPauseCount - 1) % jPauseCount; PlaySound(canvas, szSoundCursor); return true;
    case 0x28: jPauseFocus = (jPauseFocus + 1) % jPauseCount; PlaySound(canvas, szSoundCursor); return true;
    case 0x0D: JPauseActivate(canvas, root, jPauseFocus); return true;
    case 0x1B: case 0x08: JPauseActivate(canvas, root, 1); return true;
    case 0x01:
        for (int i = 0; i < jPauseCount; ++i) {
            const auto r = JPauseRow(i);
            if (Inside(Authored(lastDraw, r.fX, r.fY, r.fW, r.fH), mx, my)) { jPauseFocus = i; JPauseActivate(canvas, root, i); return true; }
        }
        return true;
    default: return false;
    }
}

// ---------------------------------------------------------------- main and profile menu extras
static Rect jMainChapters{40, 372, 180, 26}, jMainTrophies{40, 404, 180, 26}, jEnvelope{460, 372, 150, 58};

static bool JMainVisible(const char* page) { return !std::strcmp(page, "XIIIMenu"); }

static void JDrawMain(const Draw& d, float mx, float my)
{
    if (JourneySave().empty()) return;
    const bool hc = !bPadInput && Inside(Authored(d, jMainChapters.fX, jMainChapters.fY, jMainChapters.fW, jMainChapters.fH), mx, my);
    const bool ht = !bPadInput && Inside(Authored(d, jMainTrophies.fX, jMainTrophies.fY, jMainTrophies.fW, jMainTrophies.fH), mx, my);
    Box(d, jMainChapters.fX, jMainChapters.fY, jMainChapters.fW, jMainChapters.fH, hc ? Gold : White);
    Text(d, jMainChapters.fX + 90, jMainChapters.fY + 6, "Chapter selection [C]", Black, true);
    Box(d, jMainTrophies.fX, jMainTrophies.fY, jMainTrophies.fW, jMainTrophies.fH, ht ? Gold : White);
    Text(d, jMainTrophies.fX + 90, jMainTrophies.fY + 6, "Trophies [T]", Black, true);
    // Sealed until opened, per profile (KA-51).
    const auto& p = JourneyRecord();
    if (p.flags.count("sealed") && !p.flags.count("sealed.opened")) {
        const bool he = !bPadInput && Inside(Authored(d, jEnvelope.fX, jEnvelope.fY, jEnvelope.fW, jEnvelope.fH), mx, my);
        Box(d, jEnvelope.fX, jEnvelope.fY, jEnvelope.fW, jEnvelope.fH, he ? Yellow : Paper);
        Box(d, jEnvelope.fX + 60, jEnvelope.fY + 20, 30, 20, Red);
        Text(d, jEnvelope.fX + 75, jEnvelope.fY + 4, "SEALED", Navy, true);
        Text(d, jEnvelope.fX + 75, jEnvelope.fY + 42, "Open [M]", Black, true);
    }
}

static void JOpenSealed()
{
    jSealed = 0;
    jStack.clear();
    jPage = JPage::None;
    JOpen(JPage::Sealed);
}

static bool JMainKey(void* canvas, void* root, int key, float mx, float my)
{
    if (JourneySave().empty()) return false;
    const auto& p = JourneyRecord();
    auto hit = [&](const Rect& r) { return key == 0x01 && Inside(Authored(lastDraw, r.fX, r.fY, r.fW, r.fH), mx, my); };
    if (key == 0x43 || hit(jMainChapters)) { PlaySound(canvas, szSoundAccept); jFromPause = false; JOpen(JPage::Locations); return true; }
    if (key == 0x54 || hit(jMainTrophies)) { PlaySound(canvas, szSoundAccept); jFromPause = false; JOpen(JPage::Trophies); return true; }
    if (p.flags.count("sealed") && !p.flags.count("sealed.opened") && (key == 0x4D || hit(jEnvelope))) { JOpenSealed(); return true; }
    // New Game asks for New Game+ once the campaign was finished (KA-05/20).
    if ((key == 0x0D || key == 0x01) && Journey::Replays::PlusAvailable(p)) {
        auto page = JActivePage(root);
        auto newButton = JGet<void*>(page, "NewButton");
        if (newButton && FocusedControl(root) == newButton) {
            PlaySound(canvas, szSoundAccept);
            JOpen(JPage::NewGame);
            return true;
        }
    }
    return false;
}

static Rect jRenameButton{404, 445, 120, 26};

static void JDrawProfile(const Draw& d, float mx, float my)
{
    if (jSelectedProfile.empty()) return;
    const bool hot = !bPadInput && Inside(Authored(d, jRenameButton.fX, jRenameButton.fY, jRenameButton.fW, jRenameButton.fH), mx, my);
    Box(d, jRenameButton.fX, jRenameButton.fY, jRenameButton.fW, jRenameButton.fH, hot ? Grey : White);
    Text(d, jRenameButton.fX + 60, jRenameButton.fY + 5, "Rename [R]", Black, true);
    // Gold emblem for a 100 % profile (KA-50).
    if (JourneyRecord().flags.count("perfect")) {
        Box(d, 560, 60, 48, 48, Gold);
        Text(d, 584, 76, "XIII", Black, true);
    }
}

static bool JProfileKey(void* canvas, int key, float mx, float my)
{
    if (jSelectedProfile.empty()) return false;
    if (key == 0x52 || (key == 0x01 && Inside(Authored(lastDraw, jRenameButton.fX, jRenameButton.fY, jRenameButton.fW, jRenameButton.fH), mx, my))) {
        PlaySound(canvas, szSoundAccept);
        jRenameFrom = jSelectedProfile;
        jInput = jSelectedProfile;
        jFromPause = false;
        JOpen(JPage::Rename);
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- dispatch
static void JStartSection(int chapter)
{
    jChapter = chapter;
    jDiff = Journey::Replays::Preselect(static_cast<int>(JourneyRecord().count("campaign.difficulty")) - 1);
    JOpen(JPage::Difficulty);
    for (int i = 0; i < Journey::difficultyCount; ++i) if (i == jDiff) jFocus = i;
}

static void JLaunch(int chapter, int difficulty)
{
    auto go = [chapter, difficulty] {
        JCloseAll();
        if (!JStartReplay(chapter, difficulty)) JShowMessage("The replay could not be started. The campaign save is unchanged.");
    };
    auto checked = [go] {
        // Unsaved progress since the last checkpoint is lost (KA-22).
        if (jFromPause) JConfirm("Progress since the last checkpoint will be lost. Start the replay?", go);
        else go();
    };
    if (Journey::Replays::NeedsOverwrite(JourneyRecord()))
        JConfirm("This replaces your saved chapter replay. Found documents stay in your profile. Continue?", checked);
    else checked();
}

static void JActivate(void* canvas, const JHot& h)
{
    if (!h.enabled) return;
    PlaySound(canvas, szSoundAccept);
    const int a = h.act;
    if (a >= ActPause) return;
    if (a >= ActDiff) { JLaunch(jChapter, a - ActDiff); return; }
    if (a >= ActLink) { jChapter = a - ActLink; jLocation = Journey::LocationOf(jChapter); JOpen(JPage::Section); return; }
    if (a >= ActCard) { jTrophy = a - ActCard; JOpen(JPage::Trophy); return; }
    if (a >= ActPick) { jPick = a - ActPick; JOpen(JPage::Reader); return; }
    if (a >= ActSection) { jChapter = a - ActSection; JOpen(JPage::Section); return; }
    if (a >= ActTile) { jLocation = a - ActTile; JOpen(JPage::Sections); return; }
    switch (a) {
    case ActBack: JClose(); break;
    case ActContinueReplay: {
        auto go = [] { JCloseAll(); if (!JContinueReplay()) JShowMessage("The chapter replay could not be continued."); };
        if (jFromPause) JConfirm("Progress since the last checkpoint will be lost. Continue the replay?", go); else go();
        break;
    }
    case ActTrophies: JOpen(JPage::Trophies); break;
    case ActChapters: JOpen(JPage::Locations); break;
    case ActReplay: JStartSection(jChapter); break;
    case ActPrint: JOpen(JPage::Print); break;
    case ActCertificate: case ActFile:
        jPrintFull = a == ActFile;
        jInput = JourneySave().stem().string();   // the profile name is only a proposal (KA-46)
        JOpen(JPage::CodeName);
        break;
    case ActNext: {
        const auto exits = Journey::Replays::ExitsAfter(JourneyRecord(), jChapter);
        if (exits.next >= 0) { JCloseAll(); JReleaseTravel(); }
        break;
    }
    case ActAgain: JCloseAll(); js.holding = false; JStartReplay(jChapter, JourneyRecord().replay.difficulty); break;
    case ActSelection: JCloseAll(); JBackToMenu(true, false); break;
    case ActCampaign: JCloseAll(); JBackToMenu(false, true); break;
    case ActYes:
        if (jPage == JPage::Confirm) { auto yes = jConfirmYes; JClose(); if (yes) yes(); }
        else if (jPage == JPage::CodeName && !jInput.empty()) JCreateCertificate();
        else if (jPage == JPage::Rename && !jInput.empty()) {
            std::string error;
            const auto from = jRenameFrom, to = jInput;
            JClose();
            if (!_stricmp(NativeProfile().c_str(), from.c_str()))
                JShowMessage("This profile is in use by the game. Restart the game and rename it before choosing it.");
            else if (JourneyRename(from, to, error))
                JShowMessage("Renamed. Restart the game to see the new name in the profile list.");
            else
                JShowMessage(error + ". Nothing was changed.");
        }
        break;
    case ActNo: JClose(); break;
    case ActOk:
        if (jPage == JPage::Sealed) {
            if (++jSealed >= static_cast<int>(std::size(jSealedPanels))) {
                JourneyEdit([](ProfileStore::Progress& p) { p.flags.insert("sealed.opened"); });
                JClose();
            } else jOpenedAt = GetTickCount64();
        } else JClose();
        break;
    case ActNewClassic: case ActNewPlus: {
        js.plusChoice = a == ActNewPlus;
        JClose();
        auto page = JActivePage(jRoot);
        JNative(page, "NewButton");
        break;
    }
    case ActMessage: JOpenSealed(); break;
    case ActPrev: --jTrophyPage; jFocus = 0; break;
    case ActMore: ++jTrophyPage; jFocus = 0; break;
    default: break;
    }
}

static void JourneyDrawPage(const Draw& d)
{
    jHot.clear();
    switch (jPage) {
    case JPage::Locations: JDrawLocations(d); break;
    case JPage::Sections: JDrawSections(d); break;
    case JPage::Section: JDrawSection(d); break;
    case JPage::Reader: JDrawReader(d); break;
    case JPage::Trophies: JDrawTrophies(d); break;
    case JPage::Trophy: JDrawTrophy(d); break;
    case JPage::Complete: JDrawComplete(d); break;
    case JPage::Difficulty: JDrawDifficulty(d); break;
    case JPage::Confirm: JDrawConfirm(d); break;
    case JPage::Message: JDrawMessage(d); break;
    case JPage::NewGame: JDrawNewGame(d); break;
    case JPage::Print: JDrawPrint(d); break;
    case JPage::CodeName: JDrawCodeName(d, false); break;
    case JPage::Rename: JDrawCodeName(d, true); break;
    case JPage::Sealed: JDrawSealed(d); break;
    default: break;
    }
    if (!jHot.empty()) jFocus = std::clamp(jFocus, 0, static_cast<int>(jHot.size()) - 1);
}

static bool JTyping() { return jPage == JPage::CodeName || jPage == JPage::Rename; }

// Keys while a journey page is open; everything is swallowed.
static bool JourneyKey(void* canvas, int key, float mx, float my, bool hover)
{
    if (hover) {
        for (size_t i = 0; i < jHot.size(); ++i)
            if (Inside(Authored(lastDraw, jHot[i].r.fX, jHot[i].r.fY, jHot[i].r.fW, jHot[i].r.fH), mx, my)) {
                if (jFocus != static_cast<int>(i)) PlaySound(canvas, szSoundCursor);
                jFocus = static_cast<int>(i);
            }
        return true;
    }
    if (JTyping()) {
        const bool shift = GetKeyState(VK_SHIFT) < 0;
        if (key >= 0x41 && key <= 0x5A && jInput.size() < 24) { jInput += static_cast<char>(shift || jPage == JPage::CodeName ? key : key + 32); return true; }
        if (((key >= 0x30 && key <= 0x39) || key == 0x20) && jInput.size() < 24) { jInput += static_cast<char>(key); return true; }
        if (key == 0xBD && jInput.size() < 24) { jInput += shift ? '_' : '-'; return true; }
        if (key == 0x08) { if (!jInput.empty()) jInput.pop_back(); return true; }
    }
    if (jPage == JPage::Trophies && (key == 0x21 || key == 0x22)) {
        jTrophyPage += key == 0x22 ? 1 : -1;
        jFocus = 0;
        return true;
    }
    if (jPage == JPage::Trophies && key == 0x50) { JOpen(JPage::Print); return true; }
    if (jPage == JPage::Locations && key == 0x54) { JOpen(JPage::Trophies); return true; }
    const int n = static_cast<int>(jHot.size());
    switch (key) {
    case 0x25: if (n) jFocus = (jFocus + n - 1) % n; PlaySound(canvas, szSoundCursor); return true;
    case 0x27: if (n) jFocus = (jFocus + 1) % n; PlaySound(canvas, szSoundCursor); return true;
    case 0x26: if (n) jFocus = (std::max)(0, jFocus - (std::max)(1, jCols)); PlaySound(canvas, szSoundCursor); return true;
    case 0x28: if (n) jFocus = (std::min)(n - 1, jFocus + (std::max)(1, jCols)); PlaySound(canvas, szSoundCursor); return true;
    case 0x0D: if (jFocus >= 0 && jFocus < n) JActivate(canvas, jHot[jFocus]); return true;
    case 0x1B: case 0x08:
        if (jPage == JPage::Complete || jPage == JPage::Sealed) return true;   // decided by its buttons
        PlaySound(canvas, szSoundCancel);
        JClose();
        return true;
    case 0x01:
        for (size_t i = 0; i < jHot.size(); ++i)
            if (Inside(Authored(lastDraw, jHot[i].r.fX, jHot[i].r.fY, jHot[i].r.fW, jHot[i].r.fH), mx, my)) {
                jFocus = static_cast<int>(i);
                JActivate(canvas, jHot[i]);
                break;
            }
        return true;
    case 0xEC: jFocus = (std::max)(0, jFocus - 1); return true;
    case 0xED: jFocus = (std::min)((std::max)(0, n - 1), jFocus + 1); return true;
    default: return true;
    }
}
