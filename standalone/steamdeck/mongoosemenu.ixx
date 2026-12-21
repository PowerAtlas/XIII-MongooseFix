module;

#include <common.hxx>

export module mongoosemenu;

import common;

// Stands in for source/ui/mongoosemenu.ixx: no settings page here, only what the controller module
// asks about the game's own menus.
#include "../../source/ui/menu_objects.inl"

export bool MongooseMenuPadKey(int, int) { return false; }
export void MongooseMenuNotePadInput(bool) {}

class MenuObjects
{
public:
    MenuObjects()
    {
        MongooseFix::onCoreInitEvent() += []() { InitMenuObjects(GetModuleHandleW(L"Core.dll")); };
    }
} MenuObjects;
