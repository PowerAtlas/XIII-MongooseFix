#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>
#include "../source/d3d8to9/texture_cache.inl"

struct Texture
{
    int refs = 0;
    void Release() { assert(refs == 1); --refs; }
};

int main()
{
    using Cache = TextureCache<Texture>;
    Cache cache{ 10 };
    Texture objects[10]{};
    for (unsigned i = 1; i <= 4; ++i)
        cache.files.emplace(i, Cache::Entry{ L"", i == 4 ? 11u : 4u });
    auto get = [&](unsigned key) {
        return cache.Lookup(key, [&](const Cache::Entry &slot, auto reserve) -> Texture* {
            if (!reserve(slot.fileBytes)) return nullptr;
            assert(!objects[key].refs);
            ++objects[key].refs;
            return &objects[key];
        });
    };
    assert(!get(0) && !cache.misses);
    assert(get(1) && get(2) && get(1) && cache.hits == 1 && cache.misses == 2);
    assert(!get(4) && !cache.evictions && cache.resident == 8);
    cache.NextFrame();
    cache.NextFrame();
    assert(get(3) && cache.evictions == 1 && !objects[2].refs && objects[1].refs);
    assert(!get(2) && !get(2) && cache.evictions == 1);
    cache.NextFrame();
    assert(!get(2) && !get(2));
    cache.NextFrame();
    assert(get(2) && cache.evictions == 2 && !objects[1].refs);
    cache.Clear();
    assert(!cache.resident && !objects[2].refs && !objects[3].refs);
    assert(!cache.Lookup(1, [](auto&, auto) -> Texture* { return nullptr; }));
    assert(!get(1) && cache.failures == 2 && cache.failedBinds == 1);
    cache.Clear();
    assert(get(1) && cache.resident == 4);
    cache.Clear();
    assert(!objects[1].refs);
    assert(cache.Lookup(4, [&](auto&, auto reserve) {
        assert(reserve(3));
        ++objects[4].refs;
        return &objects[4];
    }));
    assert(cache.resident == 3 && cache.files.at(4).fileBytes == 11);
    cache.Clear();
    assert(!objects[4].refs);
    // Mixed case: one protected and one unprotected entry, then a request
    // that fits only by evicting the unprotected one.
    for (unsigned i = 5; i <= 9; ++i)
        cache.files.emplace(i, Cache::Entry{ L"", i == 8 ? 7u : 4u });
    assert(get(5));
    cache.NextFrame();
    assert(get(6) && cache.resident == 8);
    cache.NextFrame();  // key 5 unprotected, key 6 protected
    const auto evictionsBefore = cache.evictions;
    assert(get(7) && cache.evictions == evictionsBefore + 1);
    assert(!objects[5].refs && objects[6].refs && objects[7].refs && cache.resident == 8);
    // A reservation that exceeds budget minus protected bytes must fail
    // without evicting anything, and the retry must not reopen the file.
    cache.NextFrame();  // key 6 unprotected, key 7 protected
    const auto deferredBefore = cache.deferred;
    assert(!get(8) && cache.evictions == evictionsBefore + 1 && objects[6].refs);
    assert(cache.deferred == deferredBefore + 1 && !get(8) && cache.deferred == deferredBefore + 1);
    // After the protected entry ages out, a fitting request evicts the LRU one.
    cache.NextFrame();  // key 6 and key 7 unprotected
    assert(get(9) && cache.evictions == evictionsBefore + 2);
    assert(!objects[6].refs && objects[7].refs && objects[9].refs && cache.resident == 8);
    cache.Clear();
    assert(get(1) && get(2));
    const auto cutoff = cache.frame + 1;
    cache.NextFrame();
    assert(cache.TrimIdle(cutoff,0,2)==0);
    assert(get(2));
    cache.NextFrame();
    assert(cache.TrimIdle(cutoff,8,2)==0);
    assert(cache.TrimIdle(cutoff,0,0)==0);
    assert(cache.TrimIdle(cutoff,0,1)==4 && cache.resident==4);
    assert(!objects[1].refs && objects[2].refs);
    assert(cache.TrimIdle(cutoff,0,2)==0);
    assert(get(1));
    cache.Clear();
    puts("Texture cache tests passed");
}
