/*
 *  Emu80 v. 4.x
 *  © Viktor Pykhonin <pyk@mail.ru>, 2016-2026
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef TAPEPLAYER_H
#define TAPEPLAYER_H

#include <cstddef>
#include <cstdint>
#include <vector>

class TapeRedirector;

class TapePlayer
{
public:
    TapePlayer(TapeRedirector* tapeRedirector) : m_tapeRedirector(tapeRedirector) {}
    virtual ~TapePlayer() = default;

    virtual bool isPlaying() const = 0;
    virtual bool getSample() = 0;
    virtual bool start() = 0;
    virtual void stop() = 0;

    TapeRedirector* getTapeRedirector() {return m_tapeRedirector;}

protected:
    TapeRedirector* m_tapeRedirector;

    uint64_t getClock() const;
};


class ZxTapePlayer : public TapePlayer
{
public:
    ZxTapePlayer(TapeRedirector* tapeRedirector);

    bool isPlaying() const override {return m_stage != Stage::Stopped;}
    bool getSample() override;
    bool start() override;
    void stop() override;

    const std::vector<uint8_t>* getFlashBlock() const;
    void completeFlashBlock();

private:
    enum class BlockType {
        None,
        Standard,
        Turbo,
        PureTone,
        PulseSequence,
        PureData
    };

    enum class Stage {
        Stopped,
        Pilot,
        Sync1,
        Sync2,
        Data,
        PureTone,
        PulseSequence,
        EndPulse,
        Pause
    };

    struct Block {
        BlockType type = BlockType::None;
        std::vector<uint8_t> data;
        std::vector<uint16_t> pulses;
        uint16_t pilotLength = 2168;
        uint16_t sync1Length = 667;
        uint16_t sync2Length = 735;
        uint16_t zeroLength = 855;
        uint16_t oneLength = 1710;
        uint32_t pilotPulses = 0;
        uint8_t lastByteBits = 8;
        uint32_t pauseMs = 0;
    };

    Block m_block;
    Stage m_stage = Stage::Stopped;
    bool m_tap = false;
    bool m_level = false;
    uint64_t m_nextEdgeClock = 0;
    uint64_t m_holdUntilClock = 0;
    uint64_t m_lastClock = 0;
    uint32_t m_pulsesLeft = 0;
    size_t m_pulseIndex = 0;
    size_t m_byteIndex = 0;
    uint8_t m_bitIndex = 0;
    uint8_t m_bitsInCurrentByte = 8;
    uint8_t m_dataPulse = 0;

    bool loadNextBlock();
    bool beginBlock();
    void beginData();
    void beginDataPulse();
    void startPulse(uint16_t length);
    void advance();
    void finishBlock();
    void finishTape();

    uint64_t tstatesToTicks(uint16_t tstates) const;
    uint64_t msToTicks(uint32_t ms) const;

    uint64_t bytesRemaining() const;
    bool read8(uint8_t& value);
    bool read16(uint16_t& value);
    bool read24(uint32_t& value);
    bool read32(uint32_t& value);
    bool readData(std::vector<uint8_t>& data, uint32_t size);
    bool skipBytes(uint32_t size);
    bool fail(const char* message);
};

#endif // TAPEPLAYER_H
