// PDF structure and secrecy of the SPADS certificate (v2.4-KA-44..49).
#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <cstdio>
#include <fstream>
#include "../source/journey/certificate.hpp"

using namespace Journey;
using ProfileStore::Progress;

static int Count(const std::string& s, const std::string& what)
{
    int n = 0;
    for (size_t at = s.find(what); at != s.npos; at = s.find(what, at + 1)) ++n;
    return n;
}

// Every xref entry must point at "<n> 0 obj".
static void CheckXref(const std::string& pdf)
{
    auto at = pdf.rfind("startxref\n");
    assert(at != pdf.npos);
    const size_t xref = std::stoul(pdf.substr(at + 10));
    assert(pdf.compare(xref, 5, "xref\n") == 0);
    size_t pos = pdf.find('\n', xref + 5) + 1;
    pos = pdf.find('\n', pos) + 1;   // the free entry
    for (int n = 1;; ++n) {
        if (pdf.compare(pos, 7, "trailer") == 0) break;
        const size_t off = std::stoul(pdf.substr(pos, 10));
        const auto head = std::to_string(n) + " 0 obj";
        assert(pdf.compare(off, head.size(), head) == 0);
        pos += 20;
    }
}

int main()
{
    Progress p;
    p.chapters[0] = p.chapters[1] = ProfileStore::Reached | ProfileStore::Completed;
    FoundPick(p, 0);
    Award(p, 20261219);
    auto one = Certificate::Build(p, "MONGOOSE", 20261219, false);
    CheckXref(one);
    assert(Count(one, "/Type /Page ") == 1 && one.find("MONGOOSE") != one.npos);
    assert(one.find("ELITE") == one.npos && one.find("CERTIFIED") == one.npos);
    // Unreached missions stay unnamed in the full file.
    auto file = Certificate::Build(p, "MONGOOSE", 20261219, true);
    CheckXref(file);
    assert(file.find("banque01") != file.npos && file.find("spads01") == file.npos);
    assert(file.find("Secret") == file.npos);

    // Everything: one page still, both seals, special recommendation.
    Progress all;
    for (int c = 0; c < Campaign::count; ++c) {
        all.chapters[c] = ProfileStore::Reached | ProfileStore::Completed;
        all.best[c] = {static_cast<std::int8_t>(highest), static_cast<std::int8_t>(highest)};
    }
    for (int i = 0; i < pickCount; ++i) FoundPick(all, i);
    all.finished = 1;
    for (int i = 0; i < regularCount; ++i) all.trophies[trophies[i].id] = i % 3 ? 20261219 : 0;
    Award(all, 20261220);
    assert(OverallProgress(all).percent() == 100);
    one = Certificate::Build(all, "XIII", 20261220, false);
    CheckXref(one);
    assert(Count(one, "/Type /Page ") == 1);
    assert(one.find("ELITE") != one.npos && one.find("CERTIFIED") != one.npos);
    assert(one.find("SPECIAL RECOMMENDATION") != one.npos && one.find("MISSION ACCOMPLISHED") != one.npos);
    file = Certificate::Build(all, "XIII", 20261220, true);
    CheckXref(file);
    assert(Count(file, "/Type /Page ") == 4 + 6);   // cover, record, evidence, 42/8 -> 6, verdict
    assert(file.find("\xDC" "BERNOMMEN") != file.npos);   // retro stamp, WinAnsi

    // Jones tells complete and partial document collections apart (KA-48).
    Progress partial = all;
    partial.found &= ~(1ULL << PickIndex(32, "XIIIDocumentPick0"));
    auto a = Certificate::Jones(Certificate::Gather(all)), b = Certificate::Jones(Certificate::Gather(partial));
    assert(a != b);
    std::ofstream(std::filesystem::temp_directory_path() / "spads-sample.pdf", std::ios::binary) << file;
    std::puts("certificate ok");
    return 0;
}
