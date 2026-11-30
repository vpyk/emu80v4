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

#include <algorithm>
#include <cstring>

#include "TapePlayer.h"
#include "TapeRedirector.h"
#include "Pal.h"
#include "Globals.h"
#include "Emulation.h"
#include "Platform.h"
#include "Cpu.h"

uint64_t TapePlayer::getClock() const
{
    Platform* platform = m_tapeRedirector->getPlatform();
    uint64_t clock = g_emulation->getCurClock();
    if (platform)
        clock = std::max(clock, platform->getCpuClock());
    return clock;
}


ZxTapePlayer::ZxTapePlayer(TapeRedirector* tapeRedirector) : TapePlayer(tapeRedirector)
{
}


bool ZxTapePlayer::start()
{
    m_tap = m_tapeRedirector->m_tap;
    m_block = Block();
    m_stage = Stage::Stopped;
    m_level = false;
    m_holdUntilClock = 0;

    Platform* platform = m_tapeRedirector->getPlatform();
    if (!platform || !platform->getCpu())
        return fail("Tape player: no CPU");

    m_nextEdgeClock = getClock();
    m_lastClock = m_nextEdgeClock;

    if (m_tap)
        return loadNextBlock();

    static const uint8_t tzxHeader[8] = {0x5A, 0x58, 0x54, 0x61, 0x70, 0x65, 0x21, 0x1A};
    std::vector<uint8_t> header;
    if (!readData(header, 10) || memcmp(header.data(), tzxHeader, sizeof(tzxHeader)) != 0)
        return fail("Invalid TZX header");
    if (header[8] != 1)
        return fail("Unsupported TZX version");

    return loadNextBlock();
}


void ZxTapePlayer::stop()
{
    m_stage = Stage::Stopped;
    m_level = false;
    m_holdUntilClock = 0;
    m_block = Block();
}


const std::vector<uint8_t>* ZxTapePlayer::getFlashBlock() const
{
    if (m_block.type == BlockType::Standard && m_stage == Stage::Pilot && m_block.data.size() >= 2)
        return &m_block.data;
    return nullptr;
}


void ZxTapePlayer::completeFlashBlock()
{
    if (!getFlashBlock())
        return;

    uint32_t pauseMs = m_block.pauseMs;
    m_level = false;
    m_holdUntilClock = 0;
    m_nextEdgeClock = getClock();
    m_lastClock = m_nextEdgeClock;
    loadNextBlock();

    if (pauseMs && isPlaying()) {
        uint64_t pauseTicks = msToTicks(pauseMs);
        m_holdUntilClock = m_lastClock + pauseTicks;
        m_nextEdgeClock += pauseTicks;
    }
}


bool ZxTapePlayer::getSample()
{
    if (m_stage == Stage::Stopped)
        return false;

    uint64_t clock = getClock();
    if (clock < m_holdUntilClock) {
        m_lastClock = clock;
        return false;
    }
    if (clock <= m_lastClock)
        return m_level;
    m_lastClock = clock;

    while (m_stage != Stage::Stopped && clock >= m_nextEdgeClock)
        advance();

    return m_level;
}


uint64_t ZxTapePlayer::tstatesToTicks(uint16_t tstates) const
{
    Platform* platform = m_tapeRedirector->getPlatform();
    int kDiv = platform && platform->getCpu() ? platform->getCpu()->getKDiv() : 1;
    return uint64_t(tstates) * (kDiv > 0 ? kDiv : 1);
}


uint64_t ZxTapePlayer::msToTicks(uint32_t ms) const
{
    return uint64_t(g_emulation->getFrequency()) * ms / 1000;
}


uint64_t ZxTapePlayer::bytesRemaining() const
{
    int64_t size = m_tapeRedirector->m_file.getSize();
    int64_t pos = m_tapeRedirector->m_file.getPos();
    return pos < size ? uint64_t(size - pos) : 0;
}


bool ZxTapePlayer::read8(uint8_t& value)
{
    if (bytesRemaining() < 1)
        return false;
    value = m_tapeRedirector->m_file.read8();
    return true;
}


bool ZxTapePlayer::read16(uint16_t& value)
{
    uint8_t lo, hi;
    if (!read8(lo) || !read8(hi))
        return false;
    value = lo | (uint16_t(hi) << 8);
    return true;
}


bool ZxTapePlayer::read24(uint32_t& value)
{
    uint16_t lo;
    uint8_t hi;
    if (!read16(lo) || !read8(hi))
        return false;
    value = lo | (uint32_t(hi) << 16);
    return true;
}


bool ZxTapePlayer::read32(uint32_t& value)
{
    uint16_t lo, hi;
    if (!read16(lo) || !read16(hi))
        return false;
    value = lo | (uint32_t(hi) << 16);
    return true;
}


bool ZxTapePlayer::readData(std::vector<uint8_t>& data, uint32_t size)
{
    if (bytesRemaining() < size)
        return false;

    data.resize(size);
    for (uint32_t i = 0; i < size; ++i)
        data[i] = m_tapeRedirector->m_file.read8();
    return true;
}


bool ZxTapePlayer::skipBytes(uint32_t size)
{
    if (size > 0x7FFFFFFF || bytesRemaining() < size)
        return false;
    m_tapeRedirector->m_file.skip(size);
    return true;
}


bool ZxTapePlayer::fail(const char* message)
{
    emuLog << message << " " << m_tapeRedirector->m_fileName << "\n";
    m_tapeRedirector->closeFile();
    return false;
}


void ZxTapePlayer::finishTape()
{
    m_stage = Stage::Stopped;
    m_level = false;
    m_tapeRedirector->closeFile();
}


bool ZxTapePlayer::loadNextBlock()
{
    while (true) {
        if (bytesRemaining() == 0) {
            finishTape();
            return false;
        }

        m_block = Block();

        if (m_tap) {
            uint16_t blockSize;
            if (!read16(blockSize) || !readData(m_block.data, blockSize))
                return fail("Invalid TAP block");

            if (blockSize == 0)
                continue;

            m_block.type = BlockType::Standard;
            m_block.pilotPulses = m_block.data[0] < 0x80 ? 8063 : 3223;
            m_block.pauseMs = 1000;
            return beginBlock();
        }

        uint8_t blockId;
        if (!read8(blockId))
            return fail("Invalid TZX block");

        uint8_t size8;
        uint16_t size16;
        uint32_t size32;

        switch (blockId) {
        case 0x10: {
            uint16_t pauseMs;
            if (!read16(pauseMs) || !read16(size16) || !readData(m_block.data, size16))
                return fail("Invalid TZX standard data block");

            if (size16 == 0)
                continue;

            m_block.type = BlockType::Standard;
            m_block.pilotPulses = m_block.data[0] < 0x80 ? 8063 : 3223;
            m_block.pauseMs = pauseMs;
            return beginBlock();
        }
        case 0x11: {
            uint16_t pauseMs;
            if (!read16(m_block.pilotLength) || !read16(m_block.sync1Length) ||
                    !read16(m_block.sync2Length) || !read16(m_block.zeroLength) ||
                    !read16(m_block.oneLength) || !read16(size16))
                return fail("Invalid TZX turbo data block");
            m_block.pilotPulses = size16;
            if (!read8(m_block.lastByteBits) || !read16(pauseMs) || !read24(size32) ||
                    !readData(m_block.data, size32))
                return fail("Invalid TZX turbo data block");
            if (size32 == 0)
                continue;
            if (!m_block.pilotLength || !m_block.sync1Length || !m_block.sync2Length ||
                    !m_block.zeroLength || !m_block.oneLength || !m_block.pilotPulses ||
                    !m_block.lastByteBits || m_block.lastByteBits > 8)
                return fail("Invalid TZX turbo data timings");

            m_block.type = BlockType::Turbo;
            m_block.pauseMs = pauseMs;
            return beginBlock();
        }
        case 0x12: {
            uint16_t pulseLength, pulseCount;
            if (!read16(pulseLength) || !read16(pulseCount) || !pulseLength)
                return fail("Invalid TZX pure tone block");
            if (!pulseCount)
                continue;

            m_block.type = BlockType::PureTone;
            m_block.pilotLength = pulseLength;
            m_block.pilotPulses = pulseCount;
            return beginBlock();
        }
        case 0x13: {
            if (!read8(size8))
                return fail("Invalid TZX pulse sequence block");
            if (!size8)
                continue;

            m_block.pulses.resize(size8);
            for (unsigned i = 0; i < size8; ++i)
                if (!read16(m_block.pulses[i]) || !m_block.pulses[i])
                    return fail("Invalid TZX pulse sequence");

            m_block.type = BlockType::PulseSequence;
            return beginBlock();
        }
        case 0x14: {
            uint16_t pauseMs;
            if (!read16(m_block.zeroLength) || !read16(m_block.oneLength) ||
                    !read8(m_block.lastByteBits) || !read16(pauseMs) || !read24(size32) ||
                    !readData(m_block.data, size32))
                return fail("Invalid TZX pure data block");
            if (size32 == 0)
                continue;
            if (!m_block.zeroLength || !m_block.oneLength || !m_block.lastByteBits || m_block.lastByteBits > 8)
                return fail("Invalid TZX pure data timings");

            m_block.type = BlockType::PureData;
            m_block.pauseMs = pauseMs;
            return beginBlock();
        }
        case 0x20: {
            uint16_t pauseMs;
            if (!read16(pauseMs))
                return fail("Invalid TZX pause block");
            if (!pauseMs) {
                finishTape();
                return false;
            }

            // Emit the mandatory one millisecond opposite-level pulse before
            // entering the pause, including when the preceding block ended low.
            m_level = !m_level;
            m_stage = Stage::EndPulse;
            m_block.pauseMs = pauseMs;
            m_nextEdgeClock = getClock() + msToTicks(1);
            return true;
        }
        case 0x2A:
            // Stop the tape if 48K block.  The four-byte payload is skipped
            // here so this control block does not abort otherwise playable data.
            if (!read32(size32) || size32 != 4 || !skipBytes(size32))
                return fail("Invalid TZX stop tape block");
            continue;
        case 0x2B: {
            uint8_t level;
            if (!read32(size32) || size32 != 1 || !read8(level) || level > 1)
                return fail("Invalid TZX signal level block");
            m_level = level != 0;
            continue;
        }
        case 0x21:
        case 0x30:
            if (!read8(size8) || !skipBytes(size8))
                return fail("Invalid TZX text block");
            continue;
        case 0x22:
            continue;
        case 0x31:
            if (!skipBytes(1) || !read8(size8) || !skipBytes(size8))
                return fail("Invalid TZX message block");
            continue;
        case 0x32:
            if (!read16(size16) || !skipBytes(size16))
                return fail("Invalid TZX archive info block");
            continue;
        case 0x33:
            if (!read8(size8) || !skipBytes(uint32_t(size8) * 3))
                return fail("Invalid TZX hardware info block");
            continue;
        case 0x35:
            if (!skipBytes(16) || !read32(size32) || !skipBytes(size32))
                return fail("Invalid TZX custom info block");
            continue;
        case 0x5A: {
            static const uint8_t glueHeader[7] = {0x58, 0x54, 0x61, 0x70, 0x65, 0x21, 0x1A};
            std::vector<uint8_t> header;
            if (!readData(header, 9) || memcmp(header.data(), glueHeader, sizeof(glueHeader)) != 0)
                return fail("Invalid TZX glue block");
            continue;
        }
        default:
            return fail("Unsupported TZX block");
        }
    }
}


bool ZxTapePlayer::beginBlock()
{
    m_pulsesLeft = m_block.pilotPulses;
    m_pulseIndex = 0;

    switch (m_block.type) {
    case BlockType::Standard:
    case BlockType::Turbo:
        m_stage = Stage::Pilot;
        startPulse(m_block.pilotLength);
        return true;
    case BlockType::PureTone:
        m_stage = Stage::PureTone;
        startPulse(m_block.pilotLength);
        return true;
    case BlockType::PulseSequence:
        m_stage = Stage::PulseSequence;
        startPulse(m_block.pulses[0]);
        return true;
    case BlockType::PureData:
        beginData();
        return m_stage != Stage::Stopped;
    default:
        return fail("Invalid tape block");
    }
}


void ZxTapePlayer::startPulse(uint16_t length)
{
    m_level = !m_level;
    m_nextEdgeClock += tstatesToTicks(length);
}


void ZxTapePlayer::beginData()
{
    m_byteIndex = 0;
    m_bitIndex = 0;
    m_dataPulse = 0;
    m_stage = Stage::Data;
    m_bitsInCurrentByte = m_block.data.size() == 1 ? m_block.lastByteBits : 8;
    beginDataPulse();
}


void ZxTapePlayer::beginDataPulse()
{
    bool bit = (m_block.data[m_byteIndex] >> (7 - m_bitIndex)) & 1;
    m_stage = Stage::Data;
    startPulse(bit ? m_block.oneLength : m_block.zeroLength);
}


void ZxTapePlayer::finishBlock()
{
    // No pause: the next block continues the pulse stream, its first pulse makes the edge
    if (m_block.type == BlockType::PureTone || m_block.type == BlockType::PulseSequence || !m_block.pauseMs) {
        loadNextBlock();
        return;
    }

    // Finish the last edge with 1 ms of the opposite level before the pause
    m_level = !m_level;
    m_stage = Stage::EndPulse;
    m_nextEdgeClock += msToTicks(1);
}


void ZxTapePlayer::advance()
{
    switch (m_stage) {
    case Stage::Pilot:
        if (--m_pulsesLeft) {
            startPulse(m_block.pilotLength);
        } else {
            m_stage = Stage::Sync1;
            startPulse(m_block.sync1Length);
        }
        break;
    case Stage::Sync1:
        m_stage = Stage::Sync2;
        startPulse(m_block.sync2Length);
        break;
    case Stage::Sync2:
        beginData();
        break;
    case Stage::Data:
        if (!m_dataPulse) {
            m_dataPulse = 1;
            beginDataPulse();
            break;
        }

        m_dataPulse = 0;
        ++m_bitIndex;
        if (m_bitIndex >= m_bitsInCurrentByte) {
            m_bitIndex = 0;
            ++m_byteIndex;
            if (m_byteIndex >= m_block.data.size()) {
                finishBlock();
                break;
            }
            m_bitsInCurrentByte = m_byteIndex == m_block.data.size() - 1 ? m_block.lastByteBits : 8;
        }
        beginDataPulse();
        break;
    case Stage::PureTone:
        if (--m_pulsesLeft)
            startPulse(m_block.pilotLength);
        else
            finishBlock();
        break;
    case Stage::PulseSequence:
        ++m_pulseIndex;
        if (m_pulseIndex < m_block.pulses.size())
            startPulse(m_block.pulses[m_pulseIndex]);
        else
            finishBlock();
        break;
    case Stage::EndPulse:
        // Entered only for blocks with a non-zero pause
        m_level = false;
        m_stage = Stage::Pause;
        m_nextEdgeClock += msToTicks(m_block.pauseMs);
        break;
    case Stage::Pause:
        loadNextBlock();
        break;
    case Stage::Stopped:
        break;
    }
}
