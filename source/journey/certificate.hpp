#pragma once
// SPADS training camp certificate as a self-contained PDF (v2.4-KA-44..49):
// a one-page performance certificate or the full personnel file, both built
// from the active profile only and keeping its secrecy rules. Standard PDF
// fonts (WinAnsi), vector seals and stamps, no external files.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "rules.hpp"

namespace Journey::Certificate {
using ProfileStore::Progress;

// ---------------------------------------------------------------- assessments
struct Facts {
    int overall = 0;
    int completed = 0, reached = 0;
    int found = 0, documents = 0, documentsFound = 0, skills = 0;
    int trophies = 0, gold = 0;
    int sranks = 0;                 // visible ones only
    bool finished = false, certified = false, elite = false, perfect = false;
    std::uint64_t knockouts = 0, headshots = 0, kills = 0;
    int hardest = -1;               // highest difficulty any level was finished on
};

inline Facts Gather(const Progress& p)
{
    Facts f;
    f.overall = OverallProgress(p).percent();
    for (int c = 0; c < Campaign::count; ++c) {
        f.completed += p.has(c, ProfileStore::Completed);
        f.reached += p.has(c, ProfileStore::Reached);
        f.hardest = (std::max<int>)(f.hardest, p.best[c].any);
    }
    f.found = PicksFound(p);
    f.documents = DocumentCount();
    for (int i = 0; i < pickCount; ++i) f.documentsFound += picks[i].kind == Kind::Document && p.hasPick(i);
    f.skills = SkillsOwned(p);
    for (int i = 0; i < trophyCount; ++i)
        if (HasTrophy(p, i)) { ++f.trophies; f.gold += trophies[i].tier == Tier::Gold; }
    f.finished = CampaignFinished(p);
    f.sranks = f.finished ? SRanks(p) : 0;
    f.certified = HasTrophy(p, TrophyIndex("g_clean"));
    f.elite = HasTrophy(p, secretIndex);
    f.perfect = f.overall == 100;
    f.knockouts = p.count("ko.total");
    f.headshots = p.count("kill.headshot");
    for (auto& [key, n] : p.counters) if (key.rfind("kill.", 0) == 0 && key != "kill.headshot" && key != "kill.silent") f.kills += n;
    return f;
}

// Major Jones grades the practical work, General Carrington the whole record
// (KA-48). Missing figures are never read as failure; no hidden condition is
// ever named.
inline std::vector<std::string> Jones(const Facts& f)
{
    std::vector<std::string> out;
    if (f.completed == 0 && f.found == 0 && f.trophies == 0) {
        out.push_back("Recruit has only just reported for duty. No field record to grade yet.");
        return out;
    }
    if (f.hardest >= highest) out.push_back("Held up under the hardest conditions this camp can set.");
    else if (f.hardest >= secondHighest) out.push_back("Performs reliably under realistic conditions.");
    else if (f.hardest >= 0) out.push_back("Completed field exercises; tougher drills are recommended.");
    if (f.knockouts >= 10) out.push_back("Prefers putting hostiles to sleep over putting them in the ground. Noted with approval.");
    if (f.headshots >= 25) out.push_back("Marksmanship well above camp average.");
    else if (f.kills >= 50) out.push_back("Effective with every weapon on the rack.");
    if (f.documentsFound == f.documents) out.push_back("Recovered every Conspiracy file in the field. Nothing escapes this agent.");
    else if (f.documentsFound > 0) out.push_back("Recovered part of the Conspiracy files; some evidence is still out there.");
    else if (f.found > 0) out.push_back("Studied the field manuals carefully.");
    if (f.skills == SkillCount) out.push_back("Has mastered all eight special skills.");
    if (out.empty()) out.push_back("Solid field work. Keep training.");
    return out;
}

inline std::vector<std::string> Carrington(const Facts& f)
{
    std::vector<std::string> out;
    if (f.perfect) {
        out.push_back("I have read many files. None like this one.");
        out.push_back("SPECIAL RECOMMENDATION: cleared for any assignment, at any level, on my personal authority.");
        return out;
    }
    if (f.finished) out.push_back("Completed the full operation. The country owes this agent a debt.");
    else if (f.completed > 0) out.push_back("Operation still in progress. Record so far: " + std::to_string(f.completed) + " of 33 missions.");
    else out.push_back("Operation not yet under way.");
    if (f.certified) out.push_back("Certified for field duty without assistance of any kind.");
    if (f.trophies >= 20) out.push_back("Decorated many times over.");
    else if (f.trophies > 0) out.push_back("First decorations earned.");
    if (f.documentsFound == f.documents && f.documents) out.push_back("Every piece of the Conspiracy is now on file.");
    else if (f.finished) out.push_back("Parts of the Conspiracy remain unexplained. Worth another look.");
    if (f.overall >= 90) out.push_back("Recommended for promotion.");
    return out;
}

// ---------------------------------------------------------------- pdf writer
// UTF-8 to WinAnsi for the standard fonts; anything else becomes '?'.
inline std::string Ansi(const std::string& s)
{
    std::string out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = s[i];
        unsigned cp = c; int n = 1;
        if (c >= 0xF0 && i + 3 < s.size() + 0) { cp = ((c & 7u) << 18) | ((s[i+1] & 63u) << 12) | ((s[i+2] & 63u) << 6) | (s[i+3] & 63u); n = 4; }
        else if (c >= 0xE0 && i + 2 < s.size()) { cp = ((c & 15u) << 12) | ((s[i+1] & 63u) << 6) | (s[i+2] & 63u); n = 3; }
        else if (c >= 0xC0 && i + 1 < s.size()) { cp = ((c & 31u) << 6) | (s[i+1] & 63u); n = 2; }
        i += n;
        if (cp == 0x2013) out += '\x96';
        else if (cp == 0x2014) out += '\x97';
        else if (cp == 0x201C) out += '\x93';
        else if (cp == 0x201D) out += '\x94';
        else if (cp == 0x201E) out += '\x84';
        else if (cp == 0x2019) out += '\x92';
        else if (cp == 0x2022) out += '\x95';
        else if (cp < 0x100) out += static_cast<char>(cp);
        else out += '?';
    }
    return out;
}

inline std::string Escape(const std::string& s)
{
    std::string out;
    for (char c : Ansi(s)) {
        if (c == '(' || c == ')' || c == '\\') out += '\\';
        out += c;
    }
    return out;
}

enum Font { Sans = 1, SansBold, Serif, Script, Mono };

// Average glyph width per point size, enough for centring and wrapping.
inline double Width(const std::string& s, Font f, double size)
{
    const double em = f == Mono ? 0.6 : f == SansBold ? 0.7 : f == Script ? 0.44 : 0.52;
    return Ansi(s).size() * em * size;
}

struct Page {
    std::string ops;
    void Text(double x, double y, Font f, double size, const std::string& s, double r = 0, double g = 0, double b = 0)
    {
        char buf[160];
        std::snprintf(buf, sizeof buf, "BT %.3f %.3f %.3f rg /F%d %.1f Tf %.1f %.1f Td (", r, g, b, static_cast<int>(f), size, x, y);
        ops += buf + Escape(s) + ") Tj ET\n";
    }
    void Centre(double cx, double y, Font f, double size, const std::string& s, double r = 0, double g = 0, double b = 0)
    {
        Text(cx - Width(s, f, size) / 2, y, f, size, s, r, g, b);
    }
    // Rotated text, used for stamps.
    void Stamp(double cx, double cy, double angle, Font f, double size, const std::string& s, double r, double g, double b)
    {
        const double rad = angle * 3.14159265358979 / 180.0, c = std::cos(rad), sn = std::sin(rad);
        const double w = Width(s, f, size);
        char buf[200];
        std::snprintf(buf, sizeof buf, "q %.4f %.4f %.4f %.4f %.1f %.1f cm %.3f %.3f %.3f RG 2 w %.1f %.1f %.1f %.1f re S Q\n",
            c, sn, -sn, c, cx, cy, r, g, b, -w / 2 - 6, -size * 0.45, w + 12, size * 1.35);
        ops += buf;
        std::snprintf(buf, sizeof buf, "q %.4f %.4f %.4f %.4f %.1f %.1f cm BT %.3f %.3f %.3f rg /F%d %.1f Tf %.1f %.1f Td (",
            c, sn, -sn, c, cx, cy, r, g, b, static_cast<int>(f), size, -w / 2, -size * 0.1);
        ops += buf + Escape(s) + ") Tj ET Q\n";
    }
    void Rect(double x, double y, double w, double h, double lw, double r, double g, double b, bool fill = false)
    {
        char buf[160];
        if (fill) std::snprintf(buf, sizeof buf, "%.3f %.3f %.3f rg %.1f %.1f %.1f %.1f re f\n", r, g, b, x, y, w, h);
        else std::snprintf(buf, sizeof buf, "%.3f %.3f %.3f RG %.1f w %.1f %.1f %.1f %.1f re S\n", r, g, b, lw, x, y, w, h);
        ops += buf;
    }
    void Line(double x1, double y1, double x2, double y2, double lw, double r = 0, double g = 0, double b = 0)
    {
        char buf[128];
        std::snprintf(buf, sizeof buf, "%.3f %.3f %.3f RG %.1f w %.1f %.1f m %.1f %.1f l S\n", r, g, b, lw, x1, y1, x2, y2);
        ops += buf;
    }
    // Circle from four Bezier arcs.
    void Circle(double cx, double cy, double rad, double lw, double r, double g, double b, bool fill = false)
    {
        const double k = 0.5523 * rad;
        char buf[400];
        std::snprintf(buf, sizeof buf,
            "%.3f %.3f %.3f %s %.1f w %.1f %.1f m %.1f %.1f %.1f %.1f %.1f %.1f c %.1f %.1f %.1f %.1f %.1f %.1f c "
            "%.1f %.1f %.1f %.1f %.1f %.1f c %.1f %.1f %.1f %.1f %.1f %.1f c %s\n",
            r, g, b, fill ? "rg" : "RG", lw, cx + rad, cy,
            cx + rad, cy + k, cx + k, cy + rad, cx, cy + rad,
            cx - k, cy + rad, cx - rad, cy + k, cx - rad, cy,
            cx - rad, cy - k, cx - k, cy - rad, cx, cy - rad,
            cx + k, cy - rad, cx + rad, cy - k, cx + rad, cy, fill ? "f" : "S");
        ops += buf;
    }
    // Wraps into lines no wider than w; returns the y below the paragraph.
    double Paragraph(double x, double y, double w, Font f, double size, const std::string& s, double lead = 1.35)
    {
        std::string line, word;
        auto flush = [&] { if (!line.empty()) { Text(x, y, f, size, line); y -= size * lead; line.clear(); } };
        for (size_t i = 0; i <= s.size(); ++i) {
            if (i == s.size() || s[i] == ' ') {
                const auto candidate = line.empty() ? word : line + " " + word;
                if (Width(candidate, f, size) > w && !line.empty()) { flush(); line = word; }
                else line = candidate;
                word.clear();
            } else word += s[i];
        }
        flush();
        return y;
    }
};

inline std::string Document(const std::vector<Page>& pages)
{
    std::vector<std::string> objects;
    objects.push_back("<< /Type /Catalog /Pages 2 0 R >>");
    std::string kids;
    const int fonts = 3, first = fonts + 5;  // objects 3..7 are fonts
    for (size_t i = 0; i < pages.size(); ++i) kids += std::to_string(first + 2 * i) + " 0 R ";
    objects.push_back("<< /Type /Pages /Kids [" + kids + "] /Count " + std::to_string(pages.size()) + " >>");
    const char* base[] = {"Helvetica", "Helvetica-Bold", "Times-Roman", "Times-BoldItalic", "Courier-Bold"};
    for (auto b : base)
        objects.push_back(std::string("<< /Type /Font /Subtype /Type1 /BaseFont /") + b + " /Encoding /WinAnsiEncoding >>");
    for (size_t i = 0; i < pages.size(); ++i) {
        objects.push_back("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595 842] /Resources << /Font << "
            "/F1 3 0 R /F2 4 0 R /F3 5 0 R /F4 6 0 R /F5 7 0 R >> >> /Contents " + std::to_string(first + 2 * i + 1) + " 0 R >>");
        objects.push_back("<< /Length " + std::to_string(pages[i].ops.size()) + " >>\nstream\n" + pages[i].ops + "endstream");
    }
    std::string out = "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";
    std::vector<size_t> offsets;
    for (size_t i = 0; i < objects.size(); ++i) {
        offsets.push_back(out.size());
        out += std::to_string(i + 1) + " 0 obj\n" + objects[i] + "\nendobj\n";
    }
    const auto xref = out.size();
    out += "xref\n0 " + std::to_string(objects.size() + 1) + "\n0000000000 65535 f \n";
    char buf[32];
    for (auto o : offsets) { std::snprintf(buf, sizeof buf, "%010zu 00000 n \n", o); out += buf; }
    out += "trailer\n<< /Size " + std::to_string(objects.size() + 1) + " /Root 1 0 R >>\nstartxref\n" +
        std::to_string(xref) + "\n%%EOF\n";
    return out;
}

// ---------------------------------------------------------------- layout
inline std::string Date(std::uint32_t d)
{
    if (!d) return "";
    char buf[16];
    std::snprintf(buf, sizeof buf, "%04u-%02u-%02u", d / 10000, d / 100 % 100, d % 100);
    return buf;
}

struct Tint { double r, g, b; };
inline Tint TierTint(Tier t)
{
    switch (t) {
    case Tier::Bronze: return {0.62, 0.38, 0.17};
    case Tier::Silver: return {0.45, 0.48, 0.52};
    case Tier::Gold: return {0.78, 0.58, 0.05};
    default: return {0.32, 0.45, 0.62};
    }
}
inline const char* TierName(Tier t)
{
    switch (t) {
    case Tier::Bronze: return "BRONZE";
    case Tier::Silver: return "SILVER";
    case Tier::Gold: return "GOLD";
    default: return "PLATINUM";
    }
}

inline void Seal(Page& pg, double cx, double cy, const char* top, const char* bottom, Tint t)
{
    pg.Circle(cx, cy, 34, 2.5, t.r, t.g, t.b);
    pg.Circle(cx, cy, 28, 0.8, t.r, t.g, t.b);
    pg.Centre(cx, cy - 6, SansBold, 18, "XIII", t.r, t.g, t.b);
    pg.Centre(cx, cy + 13, SansBold, 4.6, top, t.r, t.g, t.b);
    pg.Centre(cx, cy - 19, SansBold, 4.2, bottom, t.r, t.g, t.b);
}

// Letterhead, frame and the 100 % gold edition (KA-50).
inline void Frame(Page& pg, bool perfect, const std::string& title)
{
    const Tint edge = perfect ? Tint{0.78, 0.58, 0.05} : Tint{0.1, 0.12, 0.2};
    pg.Rect(28, 28, 539, 786, perfect ? 4 : 2, edge.r, edge.g, edge.b);
    pg.Rect(34, 34, 527, 774, 0.6, edge.r, edge.g, edge.b);
    pg.Centre(297.5, 780, SansBold, 11, "SPECIAL PROJECTS AND DEPLOYMENT SERVICE", 0.1, 0.12, 0.2);
    pg.Centre(297.5, 766, Sans, 8.5, "SPADS TRAINING CAMP  \x95  PERSONNEL EVALUATION", 0.3, 0.3, 0.3);
    pg.Line(60, 758, 535, 758, 1);
    pg.Centre(297.5, 730, SansBold, 20, title);
    pg.Stamp(500, 790, -12, SansBold, 10, "CLASSIFIED", 0.75, 0.1, 0.1);
}

inline void Signatures(Page& pg, double y)
{
    pg.Line(80, y, 260, y, 0.8);
    pg.Line(335, y, 515, y, 0.8);
    pg.Text(92, y + 8, Script, 20, "S. Jones");
    pg.Text(345, y + 8, Script, 20, "B. Carrington");
    pg.Text(80, y - 12, Sans, 8, "Major Sarah Jones, Instructor");
    pg.Text(335, y - 12, Sans, 8, "General Ben Carrington, Commanding Officer");
}

inline void Identity(Page& pg, double y, const std::string& codename, std::uint32_t issued)
{
    pg.Text(70, y, Mono, 10, "CODE NAME:");
    pg.Text(170, y, Mono, 12, codename);
    pg.Text(70, y - 16, Mono, 10, "SERVICE NO.:");
    pg.Text(170, y - 16, Mono, 12, "XIII");
    pg.Text(340, y, Mono, 10, "ISSUED:");
    pg.Text(410, y, Mono, 12, Date(issued));
}

inline void Seals(Page& pg, const Facts& f, double y)
{
    // Elite has no placeholder before it is earned (KA-49).
    if (f.certified && f.elite) {
        Seal(pg, 380, y, "CERTIFIED", "FIELD OPERATIVE", {0.1, 0.3, 0.6});
        Seal(pg, 470, y, "ELITE", "FIELD OPERATIVE", {0.78, 0.58, 0.05});
    } else if (f.certified) Seal(pg, 470, y, "CERTIFIED", "FIELD OPERATIVE", {0.1, 0.3, 0.6});
    else if (f.elite) Seal(pg, 470, y, "ELITE", "FIELD OPERATIVE", {0.78, 0.58, 0.05});
}

// One A4 page, fits all 42 trophies as a tally (KA-45).
inline Page Certificate(const Progress& p, const std::string& codename, std::uint32_t issued)
{
    const auto f = Gather(p);
    Page pg;
    Frame(pg, f.perfect, "CERTIFICATE OF PERFORMANCE");
    Identity(pg, 690, codename, issued);
    pg.Centre(297.5, 615, SansBold, 54, std::to_string(f.overall) + " %", 0.1, 0.12, 0.2);
    pg.Centre(297.5, 595, Sans, 9, "OVERALL PROGRESS");
    double y = 555;
    auto row = [&](const std::string& k, const std::string& v) {
        pg.Text(90, y, Sans, 11, k); pg.Text(330, y, SansBold, 11, v); y -= 18;
    };
    row("Missions completed", std::to_string(f.completed) + " / 33");
    row("Field documents recovered", std::to_string(f.found) + " / " + std::to_string(pickCount));
    row("Conspiracy files", std::to_string(f.documentsFound) + " / " + std::to_string(f.documents));
    row("Special skills", std::to_string(f.skills) + " / " + std::to_string(SkillCount));
    row("Decorations", TrophyCounter(p));
    if (f.finished && f.sranks) row("S-Ranks", std::to_string(f.sranks));
    int tally[4]{};
    for (int i = 0; i < trophyCount; ++i) if (HasTrophy(p, i)) ++tally[static_cast<int>(trophies[i].tier)];
    y -= 6;
    const Tier order[] = {Tier::Platinum, Tier::Gold, Tier::Silver, Tier::Bronze};
    double x = 100;
    for (auto t : order) {
        const auto tint = TierTint(t);
        pg.Circle(x, y, 13, 2, tint.r, tint.g, tint.b);
        pg.Centre(x, y - 4, SansBold, 11, std::to_string(tally[static_cast<int>(t)]), tint.r, tint.g, tint.b);
        pg.Centre(x, y - 26, Sans, 7, TierName(t), tint.r, tint.g, tint.b);
        x += 70;
    }
    Seals(pg, f, y + 4);
    y -= 60;
    pg.Text(70, y, SansBold, 10, "PRACTICAL ASSESSMENT \x96 MAJOR JONES"); y -= 16;
    for (auto& s : Jones(f)) y = pg.Paragraph(80, y, 440, Serif, 11, s) - 3;
    y -= 8;
    pg.Text(70, y, SansBold, 10, "OVERALL ASSESSMENT \x96 GENERAL CARRINGTON"); y -= 16;
    for (auto& s : Carrington(f)) y = pg.Paragraph(80, y, 440, Serif, 11, s) - 3;
    if (f.perfect) pg.Stamp(430, 175, 14, SansBold, 20, "MISSION ACCOMPLISHED", 0.78, 0.58, 0.05);
    Signatures(pg, 110);
    return pg;
}

// Cover, record, chapters, collection, trophies, verdict (KA-45).
inline std::vector<Page> PersonnelFile(const Progress& p, const std::string& codename, std::uint32_t issued)
{
    const auto f = Gather(p);
    std::vector<Page> pages;
    {
        Page pg;
        Frame(pg, f.perfect, "PERSONNEL FILE");
        Identity(pg, 690, codename, issued);
        pg.Rect(70, 560, 110, 110, 1.2, 0.1, 0.12, 0.2);
        pg.Centre(125, 605, SansBold, 34, "XIII", f.perfect ? 0.78 : 0.1, f.perfect ? 0.58 : 0.12, f.perfect ? 0.05 : 0.2);
        pg.Text(210, 645, Sans, 11, "Overall progress");
        pg.Text(400, 645, SansBold, 11, std::to_string(f.overall) + " %");
        pg.Text(210, 627, Sans, 11, "Decorations");
        pg.Text(400, 627, SansBold, 11, TrophyCounter(p));
        pg.Text(210, 609, Sans, 11, "Missions completed");
        pg.Text(400, 609, SansBold, 11, std::to_string(f.completed) + " / 33");
        pg.Text(210, 591, Sans, 11, "Knockouts / headshots");
        pg.Text(400, 591, SansBold, 11, std::to_string(f.knockouts) + " / " + std::to_string(f.headshots));
        double y = 520;
        pg.Text(70, y, SansBold, 11, "PERSONAL ASSESSMENT"); y -= 18;
        for (auto& s : Jones(f)) y = pg.Paragraph(80, y, 440, Serif, 11.5, s) - 3;
        Seals(pg, f, 150);
        pages.push_back(pg);
    }
    {
        Page pg;
        Frame(pg, f.perfect, "SERVICE RECORD");
        double y = 700;
        pg.Text(70, y, SansBold, 9, "MISSION"); pg.Text(300, y, SansBold, 9, "BEST DIFFICULTY");
        pg.Text(430, y, SansBold, 9, "STATUS"); y -= 14;
        for (int c = 0; c < Campaign::count; ++c) {
            if (!ChapterVisible(p, c)) continue;  // unknown missions stay unnamed
            pg.Text(70, y, Sans, 9.5, std::string(locations[LocationOf(c)].name) + " \x96 " + Campaign::maps[c].name);
            pg.Text(300, y, Sans, 9.5, p.best[c].any >= 0 ? difficultyName[p.best[c].any] : "\x96");
            std::string status = p.has(c, ProfileStore::Completed) ? "Completed" : "In progress";
            if (SRankVisible(p, c)) status += "   S-Rank";
            pg.Text(430, y, Sans, 9.5, status);
            y -= 17;
        }
        pages.push_back(pg);
    }
    {
        Page pg;
        Frame(pg, f.perfect, "EVIDENCE AND SKILLS");
        double y = 700;
        pg.Text(70, y, SansBold, 11, "RECOVERED DOCUMENTS"); y -= 18;
        for (int i = 0; i < pickCount; ++i) {
            if (!p.hasPick(i)) continue;
            pg.Text(80, y, Sans, 10, std::string(PickTitle(i)) + "  (" + locations[LocationOf(picks[i].chapter)].name + ")");
            y -= 15;
        }
        if (!f.found) { pg.Text(80, y, Sans, 10, "None on file."); y -= 15; }
        y -= 12;
        pg.Text(70, y, SansBold, 11, "SPECIAL SKILLS"); y -= 18;
        for (int s = 0; s < SkillCount; ++s)
            if (p.hasSkill(s)) { pg.Text(80, y, Sans, 10, skillName[s]); y -= 15; }
        if (!f.skills) pg.Text(80, y, Sans, 10, "None on file.");
        pages.push_back(pg);
    }
    // Earned trophies only; the hidden gold shows once earned (KA-35/44).
    std::vector<int> earned;
    for (int i = 0; i < trophyCount; ++i) if (HasTrophy(p, i)) earned.push_back(i);
    for (size_t at = 0; at < earned.size() || at == 0; at += 8) {
        Page pg;
        Frame(pg, f.perfect, "DECORATIONS");
        double y = 690;
        if (earned.empty()) pg.Text(80, y, Sans, 11, "No decorations yet.");
        for (size_t k = at; k < earned.size() && k < at + 8; ++k) {
            const auto& t = trophies[earned[k]];
            const auto tint = TierTint(t.tier);
            pg.Rect(70, y - 52, 70, 62, 1.5, 0, 0, 0);
            pg.Rect(72, y - 50, 66, 58, 0, tint.r, tint.g, tint.b, true);
            pg.Centre(105, y - 26, SansBold, 20, "XIII", 1, 1, 1);
            pg.Text(155, y - 4, SansBold, 12, t.title);
            pg.Paragraph(155, y - 20, 280, Sans, 9, t.task);
            const auto date = p.trophies.at(t.id);
            if (date) pg.Text(155, y - 46, Mono, 9, "AWARDED " + Date(date));
            else pg.Stamp(230, y - 44, -4, SansBold, 7.5, "AUS BESTANDSAKTE ÜBERNOMMEN", 0.55, 0.1, 0.1);
            pg.Stamp(490, y - 22, -10, SansBold, 10, TierName(t.tier), tint.r, tint.g, tint.b);
            y -= 80;
        }
        pages.push_back(pg);
        if (earned.empty()) break;
    }
    {
        Page pg;
        Frame(pg, f.perfect, "FINAL EVALUATION");
        double y = 690;
        pg.Text(70, y, SansBold, 11, "PRACTICAL ASSESSMENT \x96 MAJOR JONES"); y -= 18;
        for (auto& s : Jones(f)) y = pg.Paragraph(80, y, 440, Serif, 11.5, s) - 3;
        y -= 14;
        pg.Text(70, y, SansBold, 11, "OVERALL ASSESSMENT \x96 GENERAL CARRINGTON"); y -= 18;
        for (auto& s : Carrington(f)) y = pg.Paragraph(80, y, 440, Serif, 11.5, s) - 3;
        Seals(pg, f, 260);
        if (f.perfect) pg.Stamp(300, 330, 12, SansBold, 26, "MISSION ACCOMPLISHED", 0.78, 0.58, 0.05);
        Signatures(pg, 140);
        pages.push_back(pg);
    }
    return pages;
}

inline std::string Build(const Progress& p, const std::string& codename, std::uint32_t issued, bool full)
{
    if (full) return Document(PersonnelFile(p, codename, issued));
    return Document({Certificate(p, codename, issued)});
}
}
