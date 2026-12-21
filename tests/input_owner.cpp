#include "../source/input/input_owner.inl"
#include <cassert>
int main()
{
    InputOwner input;
    assert(!input.pad(.01f,0,0,0,0));
    assert(!input.held());
    assert(input.pad(.9f,0,0,0,0));
    assert(input.held());
    assert(!input.movement(true,1,1));
    assert(!input.movement(true,-1,2));
    assert(!input.movement(true,2,3));
    assert(!input.movement(true,1,140));
    assert(input.movement(true,2,143));
    input.mouse();
    assert(!input.pad(1,0,0,0,0));
    assert(input.pad(1,0,.7f,0,0));
    assert(input.pad(1,0,.7f,0,1));
    input.mouse();
    assert(!input.pad(1,0,.7f,0,1));
    assert(input.suppressed==1);
    assert(input.pad(1,0,.7f,0,3));
    assert((input.buttons & ~input.suppressed)==2);
    assert(!input.pad(0,0,0,0,0));
    assert(!input.suppressed && !input.held());
    assert(input.pad(0,0,0,-1,0));
}
