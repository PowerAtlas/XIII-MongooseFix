// The native list is cached until restart. Keep its indices intact and
// disable activation of archived entries without touching engine-owned arrays.
namespace ProfileDelete {
static std::string pending;
static std::vector<std::string> archived;
static bool confirm = false, failed = false;

static bool Removed(const std::string& name)
{
    return std::find(archived.begin(), archived.end(), name) != archived.end();
}

static bool Hit(const Draw& d, float x, float y, float left, float top, float width)
{
    return Inside(Authored(d, left, top, width, 28), x, y);
}

static bool Editing(void* root)
{
    auto page = MenuPage(root);
    auto prop = FindProperty(page, "bEditProfile");
    return prop && (Read<uint32_t>(page, Read<int32_t>(prop, nOffsetPropertyOffset))
                    & Read<uint32_t>(prop, nOffsetBoolBitMask));
}

static void Paint(const Draw& d, void* root, float x, float y)
{
    auto name = SelectedProfile(root);
    if (name.empty() || Editing(root)) return;
    if (Removed(name))
    {
        Box(d, 305, 201, 188, 30, Ivory);
        Text(d, 399, 207, "Profile removed", Black, true);
        Box(d, 113, 298, 414, 28);
        Text(d, 320, 303, "Restart XIII to refresh the profile list.", Black, true);
        return;
    }
    if (pending.empty())
    {
        Box(d, 201, 299, 238, 28, Hit(d,x,y,201,299,238) ? Gold : White);
        Text(d, 320, 304, "Delete profile [Del]", Black, true);
        return;
    }
    Box(d, 111, 152, 424, 193, Black);
    Box(d, 107, 148, 424, 193, Ivory);
    Box(d, 107, 148, 424, 31, Gold);
    Text(d, 319, 154, failed ? "Cannot remove profile" : "Delete this profile?", Black, true);
    Text(d, 319, 191, pending.c_str(), Navy, true);
    Text(d, 319, 229, failed ? "Check your Save folder." : "A backup will be kept in", Black, true);
    Text(d, 319, 251, "Save/ProfileBackups", Black, true);
    Box(d, 140, 293, 158, 28, !confirm ? Gold : White);
    Text(d, 219, 298, "Cancel [Esc]", Black, true);
    if (!failed)
    {
        Box(d, 340, 293, 158, 28, confirm ? Gold : White);
        Text(d, 419, 298, "Delete", Black, true);
    }
}

static bool Key(void* root, int key, bool press)
{
    float x = -1, y = -1;
    if (key == 1) MousePosition(root,x,y);
    if (!pending.empty())
    {
        if (!press) return true;
        if (key == 27 || key == 8 || (key == 13 && !confirm) ||
            (key == 1 && Hit(lastDraw,x,y,140,293,158)))
            pending.clear();
        else if (!failed && (key == 37 || key == 39)) confirm = key == 39;
        else if (!failed && ((key == 13 && confirm) ||
                 (key == 1 && Hit(lastDraw,x,y,340,293,158))))
        {
            confirm = false;
            if (SelectedProfile(root) != pending || !ArchiveProfile(pending)) failed = true;
            else
            {
                archived.push_back(pending);
                pending.clear();
            }
        }
        return true;
    }
    if (Editing(root)) return false;
    auto name = SelectedProfile(root);
    if (name.empty()) return false;
    if (Removed(name))
        return key == 66 || (key == 13 && FocusedControl(root) == Read<void*>(Field(MenuPage(root),"ProfileCombo"),0))
            || (key == 1 && Inside(Authored(lastDraw,305,201,188,30),x,y));
    if (press && (key == 46 || (key == 1 && Hit(lastDraw,x,y,201,299,238))))
    {
        pending = name;
        confirm = failed = false;
        return true;
    }
    return false;
}
}
