#include "../source/ui/story_progress.h"
#include <cassert>

int main()
{
    using namespace StoryProgress;
    for (int chapter = 11; chapter <= 16; ++chapter) {
        assert(storyMap(12, chapter) == chapter + 1);
        assert(storyMap(17, chapter) == chapter + 1);
        assert(storyMap(chapter + 1, -1) == chapter + 1);
    }
    assert(storyMap(8, 14) == 8);
    assert(storyMap(24, 14) == 24);
    assert(lastStep(3, 12) == 6);
    assert(lastStep(3, 13) == 6);
    assert(lastStep(3, 14) == -1);
    assert(lastStep(4, 14) == 0);
    assert(lastStep(4, 15) == 0);
    assert(lastStep(4, 16) == 3);
    assert(lastStep(4, 17) == 5);
    assert(lastStep(4, 18) == -1);

    // Returning to a previous save must close off later disclosures again.
    for (int map = 33; map >= -1; --map) {
        const auto kim = map >= 12 ? Card::XVII : Card::Closed;
        assert(replacementKnown(map) == (map >= 12));
        assert(select(map, 'K', false, false) == kim);
        assert(select(map, 'X', false, false) == Card::XIII);
        for (int key = 1; key <= 13; key += 12) {
            assert(select(map, key, true, false) == Card::XIII);
            assert(select(map, key, false, true) == kim);
            assert(select(map, key, false, false) == Card::Closed);
        }
        assert(select(map, 27, false, true) == Card::Closed);
    }
}
