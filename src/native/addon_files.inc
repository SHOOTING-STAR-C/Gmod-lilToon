// Validate once per mounted pack at material initialization. Cache only positive
// results, keyed by immutable content name. No IMaterialVar or file handles persist.
namespace Addon {
static IBaseFileSystem *files = nullptr;
static unsigned generation = 0;
static int inspectPack(const char *name, const char *shader) {
    if (!files) {
        Warning("Gmod-lilToon: mounted filesystem unavailable.\n");
        return 0;
    }
    char path[96];
    sprintf_s(path, "shaders/fxc/%s.vcs", shader);
    auto f = files->Open(path, "rb", "GAME");
    if (!f) {
        Warning("Gmod-lilToon: cannot open %s.\n", path);
        return 0;
    }
    unsigned size = files->Size(f);
    if (size < 64 || size > 64 * 1024 * 1024 || size % 4) {
        files->Close(f);
        return 0;
    }
    // A missing or damaged addon must never force the client to load a
    // partial shader. Limit the temporary allocation and handle allocation failure.
    std::vector<unsigned> data;
    try {
        data.resize(size / 4);
    } catch (...) {
        files->Close(f);
        return 0;
    }
    int bytes = files->Read(data.data(), size, f);
    files->Close(f);
    if (bytes != int(size) || data[0] != 6 || data[1] < 2 || data[1] > 65535 ||
        data[1] != data[2] || data[3] || data[4] || data[5] != 2 || data[7] ||
        data[8] != 48 || data[9] != 0xffffffff || data[10] != size || data[11] ||
        data.back() != 0xffffffff)
        return 0;
    unsigned long long hash = 14695981039346656037ULL;
    const auto *raw = reinterpret_cast<const unsigned char *>(data.data());
    for (unsigned i = 0; i < size; ++i)
        hash = (hash ^ raw[i]) * 1099511628211ULL;
    char expected[22];
    sprintf_s(expected, "%016llx_ps30", hash);
    if (strcmp(name + strlen(name) - 21, expected))
        return 0;
    unsigned index = 0;
    for (unsigned p = 12; p < data.size() - 1;) {
        unsigned block = data[p++] ^ 0x80000000;
        if (!block || block >= 131072 || block % 4 || p + block / 4 >= data.size())
            return 0;
        unsigned end = p + block / 4;
        while (p < end) {
            if (end - p < 4 || data[p++] != index++)
                return 0;
            unsigned length = data[p++];
            if (length < 8 || length % 4 || length / 4 > end - p ||
                data[p] != 0xffff0300 || data[p + length / 4 - 1] != 0xffff)
                return 0;
            p += length / 4;
        }
    }
    return index == data[1] ? int(index) : 0;
}
int comboCount(const char *name, const char *shader) {
    struct Entry { char name[64]; int count; unsigned epoch; };
    static thread_local Entry cache[32]{};
    static thread_local unsigned next = 0;
    for (const auto &e : cache)
        if (e.epoch == generation && !strcmp(e.name, name))
            return e.count;
    int count = inspectPack(name, shader);
    if (count) {
        auto &e = cache[next++ % 32];
        strcpy_s(e.name, name);
        e.count = count;
        e.epoch = generation;
        Msg("Gmod-lilToon: mounted %s (%d combos)\n", name, count);
    }
    return count;
}
} // namespace Addon
