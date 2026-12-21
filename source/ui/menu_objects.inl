// XIII's script objects read by name: enough to follow the menus. Included inside a module, by the
// settings page and by the stand-alone Steam Deck fix.
#pragma once

// Offsets from XIII's own Core.dll; other UE2 builds lay these out four bytes further along:
//   UObject::Class      +0x24  UObject::GetClass          mov eax,[ecx+0x24]
//   UObject::Name       +0x20  UObject::GetFName          mov ecx,[ecx+0x20]
//   UField::SuperField  +0x28  UStruct::IsChildOf         mov ecx,[ecx+0x28]
//   UField::Next        +0x2C  UStruct::Link              local_1c = [local_1c+0x2c]
//   UStruct::Children   +0x40  UStruct::Link              piVar6 = [this+0x40]
//   UProperty::Offset   +0x34  UStruct::Link              PropertiesSize = ElementSize*ArrayDim + [p+0x34]
// Offset is a dword here, not the word other builds pack it into.
static constexpr auto nOffsetObjectClass = 0x24;
static constexpr auto nOffsetFieldName = 0x20;
static constexpr auto nOffsetFieldSuper = 0x28;
static constexpr auto nOffsetFieldNext = 0x2C;
static constexpr auto nOffsetStructChildren = 0x40;
static constexpr auto nOffsetPropertyOffset = 0x34;

static constexpr auto nFindName = 0;

using FNameCtor_t = void(__thiscall*)(void*, const char*, int, bool);
using GetName_t = const char*(__thiscall*)(void*);

static FNameCtor_t pFNameCtor = nullptr;
static GetName_t pGetName = nullptr;

template<class T>
static T Read(void* pBase, size_t nOffset)
{
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(pBase) + nOffset);
}

// UBoolProperty::BitMask, the same offset menuscale reads it at.
static constexpr auto nOffsetBoolBitMask = 0x64;

// Searched up the whole class chain: UObject::FindObjectField hashes one class's own fields, so
// an inherited var never resolves through it.
static void* FindProperty(void* pObject, const char* szName)
{
    if (!pObject || !pFNameCtor)
        return nullptr;

    int32_t nName = 0;
    pFNameCtor(&nName, szName, nFindName, false);

    if (!nName)
        return nullptr;

    for (auto pClass = Read<void*>(pObject, nOffsetObjectClass); pClass;
        pClass = Read<void*>(pClass, nOffsetFieldSuper))
    {
        for (auto pField = Read<void*>(pClass, nOffsetStructChildren); pField;
            pField = Read<void*>(pField, nOffsetFieldNext))
        {
            if (Read<int32_t>(pField, nOffsetFieldName) == nName)
                return pField;
        }
    }

    return nullptr;
}

static void* Field(void* pObject, const char* szName)
{
    auto pProperty = FindProperty(pObject, szName);

    return pProperty ? static_cast<uint8_t*>(pObject) + Read<int32_t>(pProperty, nOffsetPropertyOffset)
        : nullptr;
}

export const char* MongooseObjectClassName(void* pObject)
{
    if (!pObject || !pGetName)
        return "";

    auto pClass = Read<void*>(pObject, nOffsetObjectClass);
    return pClass ? pGetName(pClass) : "";
}

// By the whole chain, not the leaf: the interface object the game builds is a subclass.
static bool IsA(void* pObject, const char* szName)
{
    if (!pObject || !pGetName)
        return false;

    for (auto pClass = Read<void*>(pObject, nOffsetObjectClass); pClass;
        pClass = Read<void*>(pClass, nOffsetFieldSuper))
    {
        if (std::strcmp(pGetName(pClass), szName) == 0)
            return true;
    }

    return false;
}

static void* FocusedControl(void* pRoot)
{
    auto pPageField = Field(pRoot, "ActivePage");
    auto pPage = pPageField ? *reinterpret_cast<void**>(pPageField) : nullptr;
    auto pField = pPage ? Field(pPage, "FocusedControl") : nullptr;

    return pField ? *reinterpret_cast<void**>(pField) : nullptr;
}

static void* MenuPage(void* root)
{
    auto field = Field(root, "ActivePage");
    return field ? Read<void*>(field, 0) : nullptr;
}

static bool BoolField(void* object, const char* name)
{
    auto prop = object ? FindProperty(object, name) : nullptr;
    return prop && (Read<uint32_t>(object, Read<int32_t>(prop, nOffsetPropertyOffset))
                    & Read<uint32_t>(prop, nOffsetBoolBitMask));
}

export enum class MenuInput { Keys, Text, Raw };

// What the focused menu item does with a key: navigate, type it, or bind it to an action.
export MenuInput MongooseMenuInput(void* root)
{
    auto focused = FocusedControl(root);
    auto page = MenuPage(root);
    if (BoolField(root, "bNeedRawKey") || BoolField(page, "bNeedRawKey") || BoolField(focused, "bNeedRawKey"))
        return MenuInput::Raw;
    return focused && IsA(focused, "XIIIEditCtrl") ? MenuInput::Text : MenuInput::Keys;
}

// UObject and FName entry points out of Core.dll.
static bool InitMenuObjects(HMODULE hCore)
{
    pFNameCtor = reinterpret_cast<FNameCtor_t>(GetProcAddress(hCore, "??0FName@@QAE@PBDW4EFindName@@_N@Z"));
    pGetName = reinterpret_cast<GetName_t>(GetProcAddress(hCore, "?GetName@UObject@@QBEPBDXZ"));
    return pFNameCtor && pGetName;
}
