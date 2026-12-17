// Сборка с QtCore, qtAudioDevice.cpp и moc_qtAudioDevice.cpp без NDEBUG.
#include "qtAudioDevice.h"
#include <cassert>
#include <cstdio>
#include <cstring>

int main()
{
    EmuAudioIoDevice dev;
    dev.start();
    char block[9600];
    const auto n = dev.read(block, sizeof(block));
    std::printf("startup: %lld of %zu bytes\n", static_cast<long long>(n), sizeof(block));
    int shortReads = 0;
    for (int i = 0; i < 100; ++i) {
        for (int j = 0; j < 768; ++j) dev.addSample(0);
        if (dev.read(block, 5760) != 5760) ++shortReads;
        for (int j = 0; j < 2112; ++j) dev.addSample(0);
        if (dev.read(block, 5760) != 5760) ++shortReads;
    }
    std::printf("short 30 ms reads: %d of 200\n", shortReads);
    if (n != sizeof(block) || shortReads) return 1;
    dev.stop();
    dev.start();
    assert(dev.read(block, sizeof(block)) == sizeof(block));
    for (char c : block) assert(c == 0);

    // По 16 мс стерео, чтение через границу кольца и внутри кадра.
    for (int pass = 0; pass < 30; ++pass) {
        int16_t pcm[1536];
        for (int i = 0; i < 768; ++i) {
            pcm[2*i] = pass * 768 + i;
            pcm[2*i + 1] = -pcm[2*i];
            dev.addSample(pcm[2*i], pcm[2*i + 1]);
        }
        assert(dev.read(block, 1919) == 1919);
        assert(dev.read(block + 1919, sizeof(pcm) - 1919) == sizeof(pcm) - 1919);
        assert(!std::memcmp(block, pcm, sizeof(pcm)));
    }
    dev.addSample(-2, 3);
    const int16_t pair[] = {-2, 3};
    assert(dev.read(block, sizeof(block)) == sizeof(block));
    for (size_t i = 0; i < sizeof(block); i += sizeof(pair))
        assert(!std::memcmp(block + i, pair, sizeof(pair)));
    dev.stop();
    dev.start();
    assert(dev.read(block, 4) == 4);
    for (int i = 0; i < 4; ++i) assert(!block[i]);
}
