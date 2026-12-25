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

    assert(!replacementKnown(11) && replacementKnown(12));
    assert(shortcut('M') == Card::XI && shortcut('J') == Card::XX);
    assert(shortcut('K') == Card::XVII && shortcut('X') == Card::XIII);
    assert(shortcut(27) == Card::Closed);
    assert(at(-1) == Card::Closed && at(count) == Card::Closed);
    assert(index(Card::VeiledI) == 0);
    for (int i=0; i<count; ++i) {
        const int x=178+77*(i%5), y=44+100*(i/5);
        assert(index(at(i)) == i);
        assert(hit(x+31,y+32) == at(i));
        assert(hit(x+31,y+75) == at(i));
        assert(hit(x+64,y+30) == Card::Closed);
        assert(hit(x+30,y+83) == Card::Closed);
        const auto& file=files[i];
        assert(*file.name && *file.title && *file.first && *file.second && *file.third);
    }
}
