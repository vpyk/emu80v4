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
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <vector>

static void testLatency(int rate)
{
    EmuAudioIoDevice dev;
    dev.start(rate);
    const int period = rate / 100;
    std::vector<int16_t> pcm(2 * period);
    const int bytes = period * 4;

    // Keep pulling during a 40 ms stall, then catch up in one 50 ms step.
    // After recovery a marker should follow the retained 8 ms plus the two
    // 17 ms periods of safety margin accumulated while deferring the trim.
    for (int block = 0; block <= 40; ++block) {
        int periods = 1;
        if (block >= 10 && block < 14)
            periods = 0;
        else if (block == 14)
            periods = 5;
        for (int i = 0; i < periods * period; ++i)
            dev.addSample(block == 40 && i == 0 ? 20000 : 0);
        assert(dev.read(reinterpret_cast<char*>(pcm.data()), bytes) == bytes);
    }
    int delay = 0;
    for (;;) {
        int frame = 0;
        while (frame < period && pcm[2 * frame] < 10000)
            ++frame;
        if (frame < period) {
            delay += frame;
            break;
        }
        delay += period;
        assert(delay < rate * 50 / 1000);
        for (int i = 0; i < period; ++i)
            dev.addSample(0);
        assert(dev.read(reinterpret_cast<char*>(pcm.data()), bytes) == bytes);
    }
    std::printf("%d Hz: marker after stall at frame %d\n", rate, delay);
    assert(delay >= rate * 8 / 1000);
    assert(delay <= rate * 8 / 1000 + 2 * (rate * 17 / 1000));
    assert(pcm[2 * (delay % period)] == pcm[2 * (delay % period) + 1]);
}

static void testImmediateReadAfterTrim(int rate)
{
    EmuAudioIoDevice dev;
    dev.start(rate);
    const int period = rate / 50;
    std::vector<int16_t> pcm(2 * period);
    const int bytes = period * 4;

    // Five 20 ms reads complete an observation window with 20 ms still queued.
    // The next read arrives before any new samples and must receive the marker
    // at the end of that queue instead of samples held after an 8 ms trim.
    for (int i = 0; i < 2 * period; ++i)
        dev.addSample(0);
    for (int block = 0; block < 5; ++block) {
        if (block) {
            for (int i = 0; i < period; ++i)
                dev.addSample(block == 4 && i == period - 1 ? 20000 : 0);
        }
        assert(dev.read(reinterpret_cast<char*>(pcm.data()), bytes) == bytes);
    }
    assert(dev.read(reinterpret_cast<char*>(pcm.data()), bytes) == bytes);
    for (int i = 0; i < period - 1; ++i) {
        assert(std::abs(pcm[2*i]) < 10000);
        assert(std::abs(pcm[2*i+1]) < 10000);
    }
    assert(pcm[2*period-2] > 10000);
    assert(pcm[2*period-1] > 10000);
}


static void testTrimBeforeReadBurst(int rate)
{
    EmuAudioIoDevice dev;
    dev.start(rate);
    const int period = rate / 50;
    const int margin = 2 * (rate * 17 / 1000);
    const int target = rate * 8 / 1000 + margin;
    const int tail = target - 2 * period;
    std::vector<int16_t> pcm(2 * period);
    const int bytes = period * 4;

    for (int i = 0; i < 2 * period; ++i)
        dev.addSample(0);
    for (int block = 0; block < 5; ++block) {
        if (block) {
            for (int i = 0; i < period; ++i)
                dev.addSample(0);
        }
        assert(dev.read(reinterpret_cast<char*>(pcm.data()), bytes) == bytes);
    }

    // Execute the deferred trim, then immediately read two full periods.
    // The marker must remain at the end of the second period without holding.
    for (int i = 0; i < margin; ++i)
        dev.addSample(i == margin - tail - 2 ? 20000 : 0);
    assert(dev.read(reinterpret_cast<char*>(pcm.data()), bytes) == bytes);
    assert(dev.read(reinterpret_cast<char*>(pcm.data()), bytes) == bytes);
    for (int i = 0; i < period - 1; ++i) {
        assert(std::abs(pcm[2*i]) < 10000);
        assert(std::abs(pcm[2*i+1]) < 10000);
    }
    assert(pcm[2*period-2] > 10000);
    assert(pcm[2*period-1] > 10000);
}


static void testDisabledLatencyTrim(int rate)
{
    EmuAudioIoDevice dev;
    dev.start(rate, false);
    const int period = rate / 50;
    const int margin = 2 * (rate * 17 / 1000);
    std::vector<int16_t> pcm(2 * period);
    const int bytes = period * 4;

    for (int i = 0; i < 2 * period; ++i)
        dev.addSample(0);
    for (int block = 0; block < 5; ++block) {
        if (block) {
            for (int i = 0; i < period; ++i)
                dev.addSample(0);
        }
        assert(dev.read(reinterpret_cast<char*>(pcm.data()), bytes) == bytes);
    }

    // Without periodic trimming the marker stays after all 54 ms of queued audio.
    for (int i = 0; i < margin; ++i)
        dev.addSample(i == margin - 1 ? 20000 : 0);
    for (int block = 0; block < 3; ++block)
        assert(dev.read(reinterpret_cast<char*>(pcm.data()), bytes) == bytes);
    const int marker = margin - period - 1;
    for (int i = 0; i < marker; ++i) {
        assert(std::abs(pcm[2*i]) < 10000);
        assert(std::abs(pcm[2*i+1]) < 10000);
    }
    assert(pcm[2*marker] > 10000);
    assert(pcm[2*marker+1] > 10000);
}


static void testOverflow(int rate)
{
    EmuAudioIoDevice dev;
    dev.start(rate);
    const int limit = rate * 80 / 1000;
    const int dropped = rate * 5 / 1000;

    // Overflow while part of a filtered stereo frame is still pending.
    const int16_t pair[] = {10000, -10000};
    dev.addSample(pair[0], pair[1]);
    char frame[4];
    assert(dev.read(frame, 1) == 1);
    for (int i = 1; i < limit; ++i)
        dev.addSample(0);
    dev.addSample(25000, -25000);
    dev.addSample(0);
    assert(dev.read(frame + 1, 3) == 3);
    assert(!std::memcmp(frame, pair, sizeof(frame)));

    // The marker must survive at the exact position left by the 5 ms cut.
    std::vector<int16_t> pcm(2 * limit);
    assert(dev.read(reinterpret_cast<char*>(pcm.data()), limit * 4) == limit * 4);
    for (int i = 0; i < limit; ++i) {
        const bool marker = i == limit - dropped - 1;
        assert((pcm[2*i] > 20000) == marker);
        assert((pcm[2*i+1] < -20000) == marker);
    }
}

static void testCrossfade()
{
    EmuAudioIoDevice dev;
    dev.start(48000);
    // A 5 ms cut would jump straight from silence to full signal.
    for (int i = 0; i < 240; ++i)
        dev.addSample(0);
    for (int i = 240; i <= 3840; ++i)
        dev.addSample(16000, -16000);

    // The first 2 ms should ramp up smoothly, with opposite polarities.
    int16_t pcm[2 * 97];
    assert(dev.read(reinterpret_cast<char*>(pcm), sizeof(pcm)) == sizeof(pcm));
    assert(pcm[0] == 0 && pcm[1] == 0);
    for (int i = 1; i <= 96; ++i) {
        const int step = pcm[2*i] - pcm[2*i - 2];
        assert(step > 0 && step < 200);
        assert(std::abs(pcm[2*i] + pcm[2*i + 1]) <= 1);
    }
    assert(pcm[192] > 14000);
}

static void testFilteredBatches()
{
    // Compare 40 ms bursts with an uninterrupted stream at 96 kHz.
    EmuAudioIoDevice dev, reference;
    dev.start(96000);
    reference.start(96000);
    constexpr int batch = 3840;
    constexpr int period = 1536;
    int16_t actual[2 * period], expected[2 * period];
    int produced = 0, consumed = 0;
    const auto sample = [](int i) { return int16_t(i % 997 * 30 - 15000); };
    for (int pass = 0; pass < 10; ++pass) {
        for (int i = 0; i < batch; ++i)
            dev.addSample(sample(produced++));
        while (produced - consumed >= period) {
            for (int i = 0; i < period; ++i)
                reference.addSample(sample(consumed++));
            assert(dev.read(reinterpret_cast<char*>(actual), sizeof(actual)) == sizeof(actual));
            assert(reference.read(reinterpret_cast<char*>(expected), sizeof(expected)) == sizeof(expected));
            assert(!std::memcmp(actual, expected, sizeof(actual)));
        }
    }
}

int main()
{
    testCrossfade();
    testFilteredBatches();
    for (int rate : {8000, 22050, 44100, 48000, 96000}) {
        testLatency(rate);
        testImmediateReadAfterTrim(rate);
        testTrimBeforeReadBurst(rate);
        testDisabledLatencyTrim(rate);
        testOverflow(rate);
    }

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
