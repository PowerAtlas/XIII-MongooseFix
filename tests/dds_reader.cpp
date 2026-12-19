#include "../source/d3d8to9/dds_reader.inl"
#include <cassert>
#include <vector>
#include <cstdio>

int main()
{
    static unsigned char scratch[65536];
    for (unsigned pitch : {0, 7})
    {
        std::vector<unsigned char> data, output;
        for (unsigned w = 2048; w; w >>= 1)
            data.resize(data.size() + ((w + 3) / 4) * ((w + 3) / 4) * 8);
        for (size_t i = 0; i < data.size(); ++i) data[i] = static_cast<unsigned char>(i * 13);
        size_t pos = 0, calls = 0, old = 0;
        auto read = [&](void* dst, size_t count) {
            assert(pos + count <= data.size());
            memcpy(dst, data.data()+pos, count);
            pos += count;
            ++calls;
            return true;
        };
        DdsReader<decltype(read)> reader{read, data.size(), scratch};
        for (unsigned w = 2048; w; w >>= 1)
        {
            const unsigned rows = (w + 3) / 4, bytes = rows * 8;
            std::vector<unsigned char> mip((bytes+pitch)*rows, 0xab);
            if (!pitch) { assert(reader.copy(mip.data(), mip.size())); ++old; }
            for (unsigned i = 0; i < rows; ++i)
            {
                auto p = mip.data() + i*(bytes+pitch);
                if (pitch) { assert(reader.copy(p, bytes)); ++old; assert(p[bytes] == 0xab); }
                output.insert(output.end(), p, p+bytes);
            }
        }
        assert(output == data && pos == data.size() && calls < old);
        assert(!reader.copy(output.data(), 1));
        printf("pitch padding %u: %zu -> %zu reads\n", pitch, old, calls);
    }
    auto fail = [](void*, size_t) { return false; };
    DdsReader<decltype(fail)> bad{fail, 8, scratch};
    assert(!bad.copy(scratch, 8));
}
