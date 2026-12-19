// The render queue can bind a HUD texture after PostRender returns. Keep the
// last local selection until the next HUD frame. Only bullet_iconA uses it.
static std::atomic<unsigned> ammoVariant{};
extern "C" unsigned MongooseAmmoVariant()
{
    return ammoVariant.load(std::memory_order_relaxed);
}

static unsigned AmmoVariantFor(void* hud)
{
    auto object = [](void* owner, const char* name) -> void* {
        auto slot = static_cast<void**>(MongooseFindField(owner, name));
        return slot ? *slot : nullptr;
    };
    auto pawn = object(hud, "PawnOwner");
    if (!pawn)
        pawn = object(object(hud, "PlayerOwner"), "Pawn");
    auto weapon = object(pawn, "Weapon");
    if (!weapon)
        return 0;
    const auto name = MongooseObjectClassName(weapon);
    const auto is = [&](const char* type) { return name && !_stricmp(name, type); };
    if (is("magnum")) return 1;
    if (is("FusilPompe") || is("FusilChasse")) return 2;
    if (is("FusilSnipe")) return 3;
    if (is("arbalete") || is("ArbaleteX3")) return 6;
    if (is("Bazook")) return 7;
    if (is("m60") || is("m16") || is("kalash") || is("MiniUzi"))
    {
        // Engine.Weapon.eWeaponMode in the PC package is Auto, SemiAuto, Burst.
        auto mode = static_cast<const uint8_t*>(MongooseFindField(weapon, "WeaponMode"));
        unsigned base = is("MiniUzi") ? 8 : 3;
        return base + (mode && *mode == 0 ? 1 : mode && *mode == 2 ? 2 : 0);
    }
    return 0;
}
