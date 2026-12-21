// Standalone test for EmuAudioIoDevice; needs only QtCore and moc.
// Build and run from the repository root (Qt 6 example; for Qt 5 use
// the matching moc and Qt5Core instead):
//   moc src/qt/qtAudioDevice.h -o moc_qtAudioDevice.cpp
//   g++ -std=c++17 -fPIC -I src/qt tests/qtAudioDeviceTest.cpp \
//       src/qt/qtAudioDevice.cpp moc_qtAudioDevice.cpp \
//       $(pkg-config --cflags --libs Qt6Core) -o qtAudioDeviceTest
//   ./qtAudioDeviceTest
// The test prints progress and aborts on a failed check.
#undef NDEBUG // keep the assert() checks active even in release builds
#include "qtAudioDevice.h"
#include <cassert>
#include <cstdio>
#include <cmath>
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

    // At 96 kHz, two 40 ms batches span five 16 ms WinMM periods.
    // The second batch arrives with 768 frames still queued.
    constexpr int batch = 96000 * 40 / 1000;
    constexpr int period = 96000 * 16 / 1000;
    int produced = 0, consumed = 0;
    for (int periods : {2, 3}) {
        for (int i = 0; i < batch; ++i)
            dev.addSample(++produced);
        for (int p = 0; p < periods; ++p) {
            int16_t pcm[2 * period];
            assert(dev.read(reinterpret_cast<char*>(pcm), sizeof(pcm)) == sizeof(pcm));
            for (int i = 0; i < period; ++i) {
                ++consumed;
                if (pcm[2*i] != consumed || pcm[2*i+1] != consumed) {
                    std::fprintf(stderr, "96 kHz: expected frame %d, got (%d, %d)\n",
                                 consumed, pcm[2*i], pcm[2*i+1]);
                    return 1;
                }
            }
        }
    }

    for (int rate : {44100, 48000, 96000}) {
        dev.stop();
        dev.start(rate);
        dev.addSample(8191, -16384);
        int16_t pcm[960];
        for (int i = 0; i < rate/960; ++i) {
            assert(dev.read(reinterpret_cast<char*>(pcm), 3) == 3);
            assert(dev.read(reinterpret_cast<char*>(pcm)+3, sizeof(pcm)-3) == sizeof(pcm)-3);
        }
        for (auto v : pcm) assert(v == 0);

        for (int hz : {50, 440, 1000}) {
            double input = 0, output = 0;
            for (int j = 0; j < 100; ++j) {
                for (int k = 0; k < 480; ++k) {
                    const int tone = qRound(6000 * std::sin(6.283185307179586 * hz * (480*j+k) / rate));
                    dev.addSample(8191 + tone, -16384);
                    input += double(tone) * tone;
                }
                assert(dev.read(reinterpret_cast<char*>(pcm), sizeof(pcm)) == sizeof(pcm));
                for (int k = 0; k < 960; k += 2) {
                    assert(pcm[k+1] == 0);
                    output += double(pcm[k]) * pcm[k];
                }
            }
            const double gain = std::sqrt(output/input);
            std::printf("%d Hz, tone %d Hz, gain %.5f\n", rate, hz, gain);
            assert(gain > (hz == 50 ? 0.97 : 0.995) && gain < 1.005);
        }
    }
}
