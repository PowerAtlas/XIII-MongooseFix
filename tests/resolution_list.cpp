#include "../source/display/resolution_list.h"
#include <cassert>
#include <cstring>

int main()
{
    using namespace ResolutionList;
    const auto uhd = Ladder(3840, 2160);
    assert(uhd.size() == 7);
    assert(uhd.front() == Mode(640, 360));
    assert(uhd[1] == Mode(854, 480));
    assert(uhd[4] == Mode(1920, 1080));
    assert(uhd.back() == Mode(3840, 2160));

    // The screen's own size always appears once, in height order.
    const auto wqhd = Ladder(2560, 1600);
    assert(wqhd.size() == 8);
    assert(wqhd[6] == Mode(2560, 1600));
    assert(wqhd.back() == Mode(3456, 2160));
    const auto ultrawide = Ladder(3440, 1440);
    assert(ultrawide.size() == 7 && ultrawide[5] == Mode(3440, 1440));
    const auto eightK = Ladder(7680, 4320);
    assert(eightK.size() == 8 && eightK.back() == Mode(7680, 4320));
    assert(Ladder(0, 0)[4] == Mode(1920, 1080));

    assert(!std::strcmp(Command("SETRES 1280x720", "SETRES"), "1280x720"));
    assert(!std::strcmp(Command("  setres\t1280x720x32", "SETRES"), "1280x720x32"));
    assert(!std::strcmp(Command("GETCURRENTRES", "GETCURRENTRES"), ""));
    assert(!Command("GETCURRENTRESX", "GETCURRENTRES"));
    assert(!Command("SETRESOLUTION 1", "SETRES"));
    assert(!Command(nullptr, "SETRES"));

    assert(Parse("1280x720") == Mode(1280, 720));
    assert(Parse("1920X1080x32") == Mode(1920, 1080));
    assert(!Parse("100x100") && !Parse("1280") && !Parse("1280-720") && !Parse(""));
}
