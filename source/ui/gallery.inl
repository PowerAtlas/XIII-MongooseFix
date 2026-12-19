// The surrounding boxes, captions and input stay on the authored 640x480
// canvas. Thumbnails are submitted in normalized coordinates for DX9.
static Setting* galleryRow = nullptr;
static bool onProfile = false;
static bool fromProfile = false;
static bool modeFocus = false;
static int galleryFocus = 0;
static constexpr int pageSize = 6;

static void OpenGallery(Setting& row, bool profile)
{
    galleryRow = &row;
    fromProfile = profile;
    modeFocus = false;
    bSaveFailed = false;
    galleryFocus = std::clamp(GallerySelected(), 0, GalleryCount() - 1);
    bPageOpen = true;
}

static Rect Card(int i)
{
    return { 59.0f + (i % 3) * 178, 70.0f + (i % pageSize / 3) * 166, 166, 146 };
}

static int GalleryHit(const Draw& d, float x, float y)
{
    const int first = galleryFocus / pageSize * pageSize;
    for (int i = first; i < first + pageSize && i < GalleryCount(); ++i)
    {
        const auto r = Card(i);
        if (Inside(Authored(d, r.fX, r.fY, r.fW, r.fH), x, y))
            return i;
    }
    return -1;
}

static void DrawGallery(const Draw& d, float x, float y)
{
    Box(d, fPanelX, fPanelY, fPanelW, fPanelH, Ivory);
    Box(d, fTitleX, fTitleY, fTitleW, fTitleH, Gold);
    Text(d, 320, 8, "Profile Background", Black, true);
    const int hover = GalleryHit(d, x, y);
    if (bMouseMoved && hover >= 0)
        galleryFocus = hover;
    const int first = galleryFocus / pageSize * pageSize;
    if (bMouseMoved)
        modeFocus = Inside(Authored(d, 120, 35, 400, 28), x, y);
    Box(d,120,35,400,28,modeFocus ? Gold : White);
    Text(d, 320, 40, GalleryFollow() ? "Mode: Progress   [T]" : "Mode: Fixed   [T]", Black, true);
    for (int i = first; i < first + pageSize && i < GalleryCount(); ++i)
    {
        const auto r = Card(i);
        const bool focused = !modeFocus && galleryFocus == i;
        if (focused)
            Tile(d, d.pFondNoir, r.fX-5, r.fY-5, r.fW+10, r.fH+10, Black, nStyleNormal);
        Box(d, r.fX, r.fY, r.fW, r.fH, focused ? Gold : White);
        if (!GalleryUnlocked(i))
        {
            Text(d,r.fX+83,r.fY+62,"Locked",Grey,true);
            continue;
        }
        const auto image = Authored(d, r.fX+3, r.fY+3, 160, 116);
        if (fScreenW > 0 && fScreenH > 0)
            GalleryPreview(i, {image.fX/fScreenW, image.fY/fScreenH, image.fW/fScreenW,
                image.fH/fScreenH, bPadInput ? -1.0f : x/fScreenW, y/fScreenH});
        std::string label = i == GallerySelected() ? "* " : "";
        label += GalleryTitle(i);
        Text(d, r.fX+83, r.fY+122, label.c_str(), Black, true);
    }
    if (GalleryCount() > pageSize)
    {
        char page[48];
        std::snprintf(page, sizeof(page), "Page %d / %d", first/pageSize+1, (GalleryCount()+pageSize-1)/pageSize);
        Text(d, 320, 396, page, Black, true);
        Text(d, 104, 396, "< Prev", Black, true);
        Text(d, 536, 396, "Next >", Black, true);
    }
    Text(d, 320, 429, bSaveFailed ? "Cannot save - select a profile first" : "Enter to pin a picture     Esc to go back", Black, true);
}

static bool GalleryKey(int key, float x, float y)
{
    const int last = GalleryCount()-1;
    if (key==0x54 || (key==0x0D && modeFocus) ||
        (key==1 && Inside(Authored(lastDraw,120,35,400,28),x,y)))
    {
        bSaveFailed = !GalleryChoose(!GalleryFollow(),-1);
        galleryFocus = GallerySelected();
        return true;
    }
    if (key==0x26 && galleryFocus<3) { modeFocus=true; return true; }
    if (key==0x28 && modeFocus) { modeFocus=false; return true; }
    modeFocus=false;
    if (key == 1)
    {
        if (GalleryCount() > pageSize && Inside(Authored(lastDraw, 50, 390, 108, 30), x, y))
            key = 0x21;
        else if (GalleryCount() > pageSize && Inside(Authored(lastDraw, 482, 390, 108, 30), x, y))
            key = 0x22;
        else
        {
            const int hit = GalleryHit(lastDraw, x, y);
            if (hit < 0)
                return true;
            galleryFocus = hit;
            key = 0x0D;
        }
    }
    switch (key)
    {
    case 0x25: galleryFocus = (std::max)(0, galleryFocus-1); break;
    case 0x27: galleryFocus = (std::min)(last, galleryFocus+1); break;
    case 0x26: galleryFocus = (std::max)(0, galleryFocus-3); break;
    case 0x28: galleryFocus = (std::min)(last, galleryFocus+3); break;
    case 0x21: galleryFocus = (std::max)(0, galleryFocus-pageSize); break;
    case 0x22: galleryFocus = (std::min)(last, galleryFocus+pageSize); break;
    case 0x0D:
        if (!GalleryUnlocked(galleryFocus)) return true;
        bSaveFailed = !GalleryChoose(false,galleryFocus);
        if (bSaveFailed) return true;
        [[fallthrough]];
    case 0x1B:
    case 0x08:
        bSaveFailed=false;
        galleryRow = nullptr;
        if (fromProfile)
            bPageOpen = false;
        break;
    default: return false;
    }
    return true;
}
