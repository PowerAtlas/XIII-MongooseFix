#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include "../source/d3d8to9/texture_cache.inl"

struct Image {
    int refs = 0;
    void Release() { assert(refs == 1); --refs; }
};

int main()
{
    using Cache = TextureCache<Image>;
    Cache cache{ 100 };
    Image images[12]{};
    for (unsigned i = 0; i < 10; ++i)
        cache.files.emplace(i, Cache::Entry{L"", 10});
    auto get = [&](unsigned i) {
        return cache.Lookup(i, [&](const auto &entry, auto reserve) -> Image* {
            if (!reserve(entry.fileBytes)) return nullptr;
            assert(images[i].refs == 0);
            ++images[i].refs;
            return &images[i];
        });
    };
    for (unsigned round = 0; round < 4; ++round) {
        for (unsigned i = 0; i < 10; ++i) assert(get(i));
        cache.files.reserve(4096);
        assert(get(0) && get(4) && get(4));
        cache.NextFrame();
        assert(get(5));
        cache.NextFrame();
        assert(!cache.MakeRoom(91) && cache.resident == 100);
        assert(cache.MakeRoom(65) && cache.resident == 30);
        for (unsigned i = 0; i < 10; ++i)
            assert(images[i].refs == (i == 0 || i == 4 || i == 5));
        assert(cache.TrimIdle(cache.frame, 0, 1) == 10 && !images[0].refs);
        assert(cache.TrimIdle(cache.frame, 0, 10) == 10 && images[5].refs);
        cache.NextFrame();
        assert(cache.MakeRoom(100) && !images[5].refs);
        assert(get(4) && get(5));
        cache.Clear();
        assert(!cache.resident);
    }
}
