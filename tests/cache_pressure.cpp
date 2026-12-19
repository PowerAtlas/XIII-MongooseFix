#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>
#include "../source/d3d8to9/texture_cache.inl"

// Simulated 4096-square DXT1 images, including all mips and DDS header.
// No image allocation. Each object represents one GPU reference.
struct Image
{
    bool live = false;
    void Release() { assert(live); live = false; }
};

int main()
{
    using Cache = TextureCache<Image>;
    Cache c{ 1024u << 20 };
    constexpr size_t bytes = 11184952;
    Image images[256]{};
    for (unsigned k = 0; k < 256; ++k)
        c.files.emplace(k, Cache::Entry{L"", bytes});
    unsigned uploads = 0;
    auto bind = [&](unsigned k) {
        auto result = c.Lookup(k, [&](const Cache::Entry&, auto reserve) -> Image* {
            if (!reserve(bytes)) return nullptr;
            assert(!images[k].live);
            images[k].live = true;
            ++uploads;
            return &images[k];
        });
        assert(c.resident <= c.budget);
        return result;
    };
    for (unsigned frame = 0; frame < 60; ++frame)
    {
        for (unsigned k = 0; k < 128; ++k) bind(k);
        c.NextFrame();
    }
    printf("128 active / 60 frames: %u uploads, %llu evictions\n", uploads, c.evictions);
    assert(uploads == c.budget / bytes && c.evictions == 0 && c.deferred > 0 && !c.failures);
    const auto atChange = uploads;
    for (unsigned frame = 0; frame < 20; ++frame)
    {
        for (unsigned k = 128; k < 208; ++k) bind(k);
        c.NextFrame();
    }
    printf("80 new / 20 frames: %u uploads\n", uploads - atChange);
    assert(uploads - atChange == 80 && !c.failures && c.evictions > 0);
    for (unsigned k = 128; k < 208; ++k) assert(images[k].live);
    c.Clear();
    uploads = 0;
    const auto oldHits = c.hits;
    for (unsigned frame = 0; frame < 970; ++frame)
    {
        bind(frame % 97);
        c.NextFrame();
    }
    printf("97 rotating / 970 frames: %u uploads, %llu hits\n", uploads, c.hits - oldHits);
    assert(uploads == 97 && c.hits - oldHits == 855);
    assert(!bind(0));
    c.NextFrame();
    assert(!bind(0));
    c.NextFrame();
    assert(bind(0));
    c.Clear();

    // Idle frames and brief two-frame appearances must not trigger a new
    // upload on every visit. Sustained demand after a scene cut still wins.
    auto sweep = [&](unsigned count, unsigned visible, unsigned idle) {
        uploads = 0;
        const auto evictions = c.evictions;
        for (unsigned round = 0; round < 10; ++round)
            for (unsigned key = 0; key < count; ++key)
            {
                for (unsigned i = 0; i < visible; ++i)
                {
                    bind(key);
                    c.NextFrame();
                }
                for (unsigned i = 0; i < idle; ++i) c.NextFrame();
            }
        printf("%u rotating (%u visible, %u idle): %u uploads\n", count, visible, idle, uploads);
        assert(uploads == count && c.evictions - evictions == count - c.budget / bytes);
        for (unsigned i = 0; i < 3; ++i)
        {
            for (unsigned key = 0; key < 80; ++key) bind(key);
            c.NextFrame();
        }
        for (unsigned key = 0; key < 80; ++key) assert(images[key].live);
        c.Clear();
    };
    sweep(97, 1, 1);
    sweep(121, 1, 0);
    sweep(97, 2, 0);
    for (const auto& image : images) assert(!image.live);
}
