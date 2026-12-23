// Сборка с QtCore, qtAudioDevice.cpp и moc_qtAudioDevice.cpp без NDEBUG.
#include "qtAudioDevice.h"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <cstring>

// После четырёх запросов без данных эмулятор догоняет часы за один шаг.
// Измеряем положение следующего импульса относительно начала его блока.
static void testLatency(int rate)
{
    EmuAudioIoDevice dev;
    dev.start(rate);
    const int period = rate / 100;
    int16_t pcm[2 * 960];
    for (int block = 0; block <= 60; ++block) {
        const int periods = block == 14 ? 5 : (block >= 10 && block < 14 ? 0 : 1);
        for (int i = 0; i < periods * period; ++i)
            dev.addSample(block == 60 && i == 0 ? 20000 : 0);
        const int bytes = period * 4;
        assert(dev.read(reinterpret_cast<char*>(pcm), bytes) == bytes);
    }
    int delay = 0;
    while (delay < period && pcm[2 * delay] < 10000)
        ++delay;
    std::printf("%d Hz: marker after stall at frame %d of %d\n", rate, delay, period);
    assert(delay < period && delay <= rate / 125);
    assert(pcm[2 * delay] == pcm[2 * delay + 1]);

    // При переполнении сохраняем начатый кадр и самые свежие данные.
    dev.stop();
    dev.start(rate);
    const int16_t pair[] = {10000, -10000};
    dev.addSample(pair[0], pair[1]);
    char frame[4];
    assert(dev.read(frame, 1) == 1);
    for (int i = 0; i < 8192; ++i)
        dev.addSample(0);
    dev.addSample(25000, -25000);
    dev.addSample(0);
    assert(dev.read(frame + 1, 3) == 3);
    assert(!std::memcmp(frame, pair, sizeof(frame)));
    int markers = 0;
    for (int i = 0; i < 4096; ++i) {
        assert(dev.read(reinterpret_cast<char*>(pcm), 4) == 4);
        if (pcm[0] > 20000 && pcm[1] < -20000)
            ++markers;
    }
    assert(markers == 1);
}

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

    for (int rate : {44100, 48000, 96000}) {
        testLatency(rate);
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
