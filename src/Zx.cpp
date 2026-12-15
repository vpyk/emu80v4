/*
 *  Emu80 v. 4.x
 *  © Viktor Pykhonin <pyk@mail.ru>, 2025-2026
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

#include <cstring>
#include <sstream>
#include <algorithm>

#include "Globals.h"
#include "Memory.h"
#include "Zx.h"
#include "Emulation.h"
#include "EmuWindow.h"
#include "Platform.h"
#include "CpuZ80.h"
#include "Fdc1793.h"
#include "TapeRedirector.h"
#include "TapePlayer.h"
#include "CpuHook.h"
#include "GenericModules.h"
#include "WavReader.h"
#include "GeneralSound.h"

using namespace std;


void ZxCore::draw()
{
    m_window->drawFrame(m_crtRenderer->getPixelData());
    m_window->endDraw();
}


void ZxCore::setInt(bool state)
{
    CpuZ80* cpu = static_cast<CpuZ80*>(m_platform->getCpu());
    cpu->setIntLine(state, 7);
}


void ZxCore::initConnections()
{
    PlatformCore::initConnections();

    REG_INPUT("int", ZxCore::setInt);
}


void ZxCore::attachCrtRenderer(CrtRenderer* crtRenderer)
{
    m_crtRenderer = crtRenderer;
}


bool ZxCore::setProperty(const string& propertyName, const EmuValuesList& values)
{
    if (PlatformCore::setProperty(propertyName, values))
        return true;

    if (propertyName == "crtRenderer") {
        attachCrtRenderer(static_cast<ZxRenderer*>(g_emulation->findObject(values[0].asString())));
        return true;
    }
    return false;
}


KempstonMouse::KempstonMouse()
{
    setScreenSize(256, 192);
    m_relative = true;
    useActivityTimeout(1000);
}


void KempstonMouse::reset()
{
    MouseDevice::reset();
    m_x = m_y = 0;
    m_wheel = 0x0F;
}


bool KempstonMouse::setProperty(const string& propertyName, const EmuValuesList& values)
{
    if (MouseDevice::setProperty(propertyName, values))
        return true;

    if (propertyName == "crtRenderer") {
        m_renderer = static_cast<ZxRenderer*>(g_emulation->findObject(values[0].asString()));
        return true;
    } else if (propertyName == "wheel") {
        if (values[0].asString() == "yes" || values[0].asString() == "no") {
            m_wheelEnabled = values[0].asString() == "yes";
            return true;
        }
    }

    return false;
}


string KempstonMouse::getPropertyStringValue(const string& propertyName)
{
    string res = MouseDevice::getPropertyStringValue(propertyName);
    if (res != "")
        return res;

    if (propertyName == "wheel")
        return m_wheelEnabled ? "yes" : "no";

    return "";
}


uint8_t KempstonMouse::readByte(int reg)
{
    markActivity();

    if (reg == 3)
        return m_x;
    if (reg == 7)
        return m_y;

    uint8_t value = 0xFF;
    int b = buttons();
    if (b & 2)
        value &= ~0x01;
    if (b & 1)
        value &= ~0x02;
    if (b & 4)
        value &= ~0x04;
    if (m_wheelEnabled)
        value = (value & 0x0F) | uint8_t(m_wheel << 4);
    return value;
}


bool KempstonMouse::frameToMouse(int fx, int fy, int& x, int& y)
{
    int row;
    if (!m_renderer || !m_renderer->frameToScreen(fx, fy, x, row))
        return false;
    y = 191 - row;
    return true;
}


void KempstonMouse::onMove(int dx, int dy)
{
    m_x = uint8_t(m_x + dx);
    m_y = uint8_t(m_y + dy);
}


void KempstonMouse::onWheel(int steps)
{
    m_wheel = uint8_t(m_wheel + steps) & 0x0F;
}


string KempstonMouse::getMouseInfoExt()
{
    ostringstream oss;
    oss << "counter=" << int(m_x) << "," << int(m_y);
    if (m_wheelEnabled)
        oss << " wheel=" << int(m_wheel);
    return oss.str();
}


void ZxPorts::reset()
{
    m_bdiActive = false;
}


void ZxPorts::initConnections()
{
    AddressableDevice::initConnections();

    REG_INPUT("kbdMatrixData", ZxPorts::setKbdMatrixData);
    REG_INPUT("bdiActive", ZxPorts::setBdiActive);

    m_kbdMaskOutput = registerOutput("kbdMatrixMask");
    m_portFEOutput = registerOutput("portFE");
    m_port7FFDOutput = registerOutput("port7FFD");
}


void ZxPorts::setKbdMatrixData(int data)
{
    m_kbdMatrixData = data;
}


uint8_t ZxPorts::readByte(int addr)
{
    if (!(addr & 1)) {
        // port FE
        int kbdMatrixMask = (addr >> 8) & 0xFF;
        m_kbdMaskOutput->setValue(kbdMatrixMask);
        // recieve kbdData from Keyboard here
        return (m_kbdMatrixData & 0x1F) + (g_emulation->getWavReader()->getCurValue() ? 0x40 : 0x00) + 0xa0;
    } else if (!(addr & 2)) {
        // port FD
        if (m_ay && (addr >> 8) == 0xFF)
            return m_ay->readByte(0);
    } else if (m_gs && (addr & 0xf7) == 0xb3) {
        return m_gs->readByte((addr >> 3) & 1);
    } else {
        if (m_bdiActive && m_fdc && (addr & 3) == 3) {
            if (addr & 0x80)
                return m_fddRegister->readByte((addr >> 5) & 3);
            else
                return m_fdc->readByte((addr >> 5) & 3);
        }

        // Kempston mouse: A9 = 1, A5 = 0; A8/A10 select buttons, X or Y
        if (m_mouse && (addr & 0x0220) == 0x0200) {
            int reg = (addr >> 8) & 7;
            if (reg == 2 || reg == 3 || reg == 7)
                return m_mouse->readByte(reg);
        }
    }

    return getUnattachedPortValue();
}


uint8_t ZxPorts::getUnattachedPortValue()
{
    return m_renderer ? m_renderer->getFloatingBusValue() : 0xFF;
}


void ZxPorts::writeByte(int addr, uint8_t value)
{
    if (!(addr & 1)) {
        // port FE
        m_portFEOutput->setValue(value);
    } else if (!(addr & 2)) {
        // port FD

        addr >>= 8;

        if ((addr & 0xC0) == 0x40) {
            // 128K FD register
            if (m_128kMode)
                m_port7FFDOutput->setValue(value);
        } else if ((addr & 0xC0) == 0xC0) {
            // AY address reg
            if (m_ay)
                m_ay->writeByte(1, value);
        } else if ((addr & 0xC0) == 0x80) {
            // AY data register
            if (m_ay)
                m_ay->writeByte(0, value);
        }
        /*if (m_128kMode && (addr & 0x20)) {
            // 48K mode
            m_ramPageOutput->setValue(0); // ?
            m_romPageOutput->setValue(1);
            m_screenPageOutput->setValue(0);
            m_128kMode = false;
        }*/
    } else if (m_gs && (addr & 0xf7) == 0xb3) {
        m_gs->writeByte((addr >> 3) & 1, value);
    } else {
        if (m_bdiActive && m_fdc && (addr & 3) == 3) {
            if (addr & 0x80)
                m_fddRegister->writeByte((addr >> 5) & 3, value);
            else
                m_fdc->writeByte((addr >> 5) & 3, value);
        }
    }
}


bool ZxPorts::setProperty(const string& propertyName, const EmuValuesList& values)
{
    if (AddressableDevice::setProperty(propertyName, values))
        return true;

    if (propertyName == "ay") {
        m_ay = static_cast<AddressableDevice*>(g_emulation->findObject(values[0].asString()));
        return true;
    } else if (propertyName == "mouse") {
        m_mouse = static_cast<KempstonMouse*>(g_emulation->findObject(values[0].asString()));
        return true;
    } else if (propertyName == "fdc") {
        m_fdc = static_cast<Fdc1793*>(g_emulation->findObject(values[0].asString()));
        return true;
    } else if (propertyName == "fddRegister") {
        m_fddRegister = static_cast<Register*>(g_emulation->findObject(values[0].asString()));
        return true;
    } else if (propertyName == "gsPorts") {
        m_gs = static_cast<GsPorts*>(g_emulation->findObject(values[0].asString()));
        return true;
    } else if (propertyName == "renderer") {
        m_renderer = static_cast<ZxRenderer*>(g_emulation->findObject(values[0].asString()));
        return true;
    } else if (propertyName == "mode") {
        if (values[0].asString() == "128k" || values[0].asString() == "48k" || values[0].asString() == "pentagon") {
            m_128kMode = values[0].asString() != "48k";
            return true;
        }
        return false;
    }
    return false;
}


ZxKeyboard::ZxKeyboard()
{
    ZxKeyboard::resetKeys();
}


void ZxKeyboard::initConnections()
{
    Keyboard::initConnections();

    REG_INPUT("matrixMask", ZxKeyboard::setMatrixMask);
    m_dataOutput = registerOutput("matrixData");
}


void ZxKeyboard::resetKeys()
{
    for (int i = 0; i < 8; i++)
        m_keys[i] = 0;
}


ZxRenderer::ZxRenderer() : m_curFrameClock(m_curClock)
{
    const int pixelFreq = 7; // MHz
    const int maxBufSize = 365 * 288; // 365 = 704 / 13.5 * 7 (pixelFreq)

    m_sizeX = m_prevSizeX = 256;
    m_sizeY = m_prevSizeY = 192;
    m_aspectRatio = m_prevAspectRatio = 5184. / 704 / pixelFreq;
    m_bufSize = m_prevBufSize = m_sizeX * m_sizeY;
    m_pixelData = new uint32_t[maxBufSize];
    m_prevPixelData = new uint32_t[maxBufSize];
    memset(m_pixelData, 0, m_bufSize * sizeof(uint32_t));
    memset(m_prevPixelData, 0, m_prevBufSize * sizeof(uint32_t));

    m_fullFrame = new uint32_t[320 * 456];
    memset(m_fullFrame, 0, 320 * 456 * sizeof(uint32_t));

    m_ticksPerTState = g_emulation->getFrequency() * 2 / 7000000;

    m_flashCnt = 0;
}


ZxRenderer::~ZxRenderer()
{
    if (m_fullFrame)
        delete[] m_fullFrame;
}


void ZxRenderer::renderFrame()
{
    swapBuffers();

    if (m_showBorder) {
        m_sizeX = 365;
        m_sizeY = 288;
        m_aspectRatio = double(m_sizeY) * 4 / 3 / m_sizeX;

        for (int i = 0; i < 288; i++)
            memcpy(m_pixelData + m_sizeX * i, m_fullFrame + (i + m_vOffset /*m_visibleScanLine - 40*/) * m_linePixels - 50/*73*/, m_sizeX * 4);

    } else {
        m_sizeX = 256;
        m_sizeY = 192;
        m_aspectRatio = 576.0 * 9 / 704 / 7;

        for (int i = 0; i < 192; i++)
            memcpy(m_pixelData + m_sizeX * i, m_fullFrame + ((i + m_visibleScanLine) * m_linePixels), m_sizeX * 4);
    }

    m_flashCnt = (m_flashCnt + 1) & 0x1F;
}


void ZxRenderer::operate()
{
    advanceTo(m_curClock/* + 8 * m_ticksPerTState*/);

    if (m_intActive) {
        m_intActive = false;
        m_intOutput->setValue(false);
        m_curClock += m_ticksPerTState * (m_lineTStates - 32);
        return;
    }

    m_curScanLine = (m_curScanLine + 1) % m_scanLines;

    if (m_curScanLine == 0) {
        m_intActive = true;
        m_intOutput->setValue(true);
        // Rebase the drawing cursor together with the frame clock.
        m_curFrameTState -= (m_curClock - m_curFrameClock) / m_ticksPerTState;
        m_curFrameClock = m_curClock;
        m_curClock += m_ticksPerTState * 32;
        renderFrame();
        g_emulation->screenUpdateReq();
        return;
    }

    m_curClock += m_ticksPerTState * m_lineTStates;
}


void ZxRenderer::advanceTo(uint64_t clocks)
{
    int toFrameTState = (int64_t(clocks) - int64_t(m_curFrameClock)) / m_ticksPerTState + m_bias;

    // A CPU bus access can reach the next frame before operate() does.
    while (m_curFrameTState < toFrameTState) {
        int line = m_curFrameTState / m_lineTStates;
        int fromTState = m_curFrameTState % m_lineTStates;
        int count = min(toFrameTState - m_curFrameTState, m_lineTStates - fromTState);
        drawLine(line % m_scanLines, fromTState, fromTState + count - 1);
        m_curFrameTState += count;
    }
}

void ZxRenderer::drawLine(int scanLine, int fromTState, int toTState)
{
    int row = scanLine - m_visibleScanLine;
    bool screenLine = row >= 0 && row < 192;
    uint32_t* pixels = m_fullFrame + scanLine * m_linePixels;

    if (screenLine && fromTState < 128) {
        int bitmapAddr = ((row & 0xC0) << 5) | ((row & 7) << 8) | ((row & 0x38) << 2);
        int attrAddr = 0x1800 + (row / 8) * 32;
        if (m_model == ZM_PENTAGON) {
            for (int col = fromTState / 4; col <= min(toTState / 4, 31); ++col) {
                int first = max(0, fromTState - col * 4) * 2;
                int last = min(3, toTState - col * 4) * 2 + 1;
                if (first == 0) {
                    const uint8_t* screen = m_screenMemory[m_screenPage];
                    m_savedBt = screen[bitmapAddr + col];
                    m_savedAttr = screen[attrAddr + col];
                }
                drawScreenByte(pixels + col * 8, m_savedBt, m_savedAttr, first, last);
            }
        } else {
            int fetchOffset = getUlaFetchStart() - m_visibleScanLine * m_lineTStates;
            for (int t = max(0, fromTState - fetchOffset); t <= min(123, toTState - fetchOffset); ++t) {
                int phase = t % 8;
                if (phase >= 4)
                    continue;

                int index = (t / 8) * 4 + phase;
                int col = index / 2;
                const uint8_t* screen = m_screenMemory[m_screenPage];
                if (phase & 1) {
                    uint8_t attr = screen[attrAddr + col];
                    m_ulaBytes[row][index] = attr;
                    drawScreenByte(pixels + col * 8, m_ulaBytes[row][index - 1], attr, 0, 7);
                } else {
                    m_ulaBytes[row][index] = screen[bitmapAddr + col];
                }
            }
        }
    }

    int borderStart = max(fromTState, screenLine ? 128 : 0);
    if (borderStart <= toTState) {
        int first = m_model == ZM_PENTAGON ? borderStart * 2 : (borderStart / 4) * 8;
        int end = m_model == ZM_PENTAGON ? (toTState + 1) * 2 : (toTState / 4 + 1) * 8;
        fill(pixels + first, pixels + end, zxPalette[m_borderColor]);
    }
}


void ZxRenderer::drawScreenByte(uint32_t* pixels, uint8_t bitmap, uint8_t attr, int first, int last)
{
    int bright = (attr & 0x40) >> 3;
    uint32_t ink = zxPalette[(attr & 7) + bright];
    uint32_t paper = zxPalette[((attr >> 3) & 7) + bright];
    if ((attr & 0x80) && (m_flashCnt & 0x10))
        swap(ink, paper);

    for (int p = first; p <= last; ++p)
        pixels[p] = (bitmap & (0x80 >> p)) ? ink : paper;
}


void ZxRenderer::initConnections()
{
    CrtRenderer::initConnections();

    m_intOutput = registerOutput("int");
    REG_INPUT("borderColor", ZxRenderer::setBorderColor);
    REG_INPUT("screenPage", ZxRenderer::setScreenPage);
}


void ZxRenderer::advanceToBusAccess()
{
    // An I/O or memory write takes effect 3 or 2 (48K) T-states after the M-cycle begins
    if (m_model != ZM_48K)
        advanceTo(m_cpu->getCurMCycleClock() + 3 * m_ticksPerTState);
    else
        advanceTo(m_cpu->getCurMCycleClock() + 1 * m_ticksPerTState);
}


// Frame T-state at which the ULA contention begins, -1 if there is no contention
int ZxRenderer::getUlaStart()
{
    switch (m_model) {
    case ZM_48K:
        return m_visibleScanLine * m_lineTStates - 1; // 14335
    case ZM_128K:
        return m_visibleScanLine * m_lineTStates - 3; // 14361
    default:
        return -1;
    }
}


int ZxRenderer::getFrameTState(uint64_t clock)
{
    // A frame boundary may be crossed during an instruction
    return (int64_t(clock) - int64_t(m_curFrameClock)) / m_ticksPerTState % (m_lineTStates * m_scanLines);
}


int ZxRenderer::getContentionDelay(uint64_t clock)
{
    static const int delays[8] = {6, 5, 4, 3, 2, 1, 0, 0};

    int ulaStart = getUlaStart();
    if (ulaStart < 0)
        return 0;

    int t = getFrameTState(clock) - ulaStart;
    if (t < 0 || t >= 192 * m_lineTStates)
        return 0;

    int linePos = t % m_lineTStates;
    return linePos < 128 ? delays[linePos % 8] : 0;
}


int ZxRenderer::getUlaFetchStart()
{
    return getUlaStart() + 3;
}


uint8_t ZxRenderer::getFloatingBusValue()
{
    if (m_model == ZM_PENTAGON)
        return 0xFF;

    // Sample on the last T-state of the I/O cycle, after contention.
    uint64_t sampleClock = m_cpu->getCurMCycleClock() + 3 * m_ticksPerTState;
    int t = getFrameTState(sampleClock) - getUlaFetchStart();
    if (t < 0 || t >= 192 * m_lineTStates)
        return 0xFF;

    int linePos = t % m_lineTStates;
    int phase = linePos % 8;
    if (linePos >= 128 || phase >= 4)
        return 0xFF;

    // advanceTo() excludes its end point. Include the ULA fetch on the sample tick.
    advanceTo(sampleClock + m_ticksPerTState);
    return m_ulaBytes[t / m_lineTStates][(linePos / 8) * 4 + phase];
}


void ZxRenderer::setBorderColor(uint8_t color)
{
    advanceToBusAccess();
    m_borderColor = color;
}


void ZxRenderer::setScreenPage(int screenPage)
{
    if (screenPage >=0 && screenPage <= 1) {
        advanceToBusAccess();
        m_screenPage = screenPage;
    }
}


void ZxRenderer::vidMemWriteNotify(int screenPage)
{
    if (screenPage == m_screenPage)
        advanceToBusAccess();
}


bool ZxRenderer::frameToScreen(int fx, int fy, int& x, int& row)
{
    if (m_showBorder) {
        fx -= 50;
        fy += m_vOffset - m_visibleScanLine;
    }

    if (fx < 0 || fx >= 256 || fy < 0 || fy >= 192)
        return false;

    x = fx;
    row = fy;
    return true;
}


void ZxRenderer::toggleColorMode()
{
    m_colorMode = !m_colorMode;
}


void ZxRenderer::toggleCropping()
{
    m_showBorder = !m_showBorder;
}


void ZxRenderer::setModel(ZxModel model)
{
    m_model = model;

    switch (model) {
    case ZM_48K:
        m_lineTStates = 224;
        m_linePixels = 448;
        m_scanLines = 312;
        m_visibleScanLine = 64;
        m_bias = 0;
        m_vOffset = 24;
        break;
    case ZM_128K:
        m_lineTStates = 228;
        m_linePixels = 456;
        m_scanLines = 311;
        m_visibleScanLine = 63;
        m_bias = 0;
        m_vOffset = 23;
        break;
    case ZM_PENTAGON:
        m_lineTStates = 224;
        m_linePixels = 448;
        m_scanLines = 320;
        m_visibleScanLine = 81;
        m_bias = 156;
        m_vOffset = 32;
        break;
    default:
        break;
    }
}


bool ZxRenderer::setProperty(const string& propertyName, const EmuValuesList& values)
{
    if (CrtRenderer::setProperty(propertyName, values))
        return true;

    if (propertyName == "screenMemory") {
        int n = values[1].asInt();
        if (n >= 0 && n <= 1) {
            m_screenMemory[n] = static_cast<Ram*>(g_emulation->findObject(values[0].asString()))->getDataPtr();
            return true;
        }
        return false;
    } else if (propertyName == "visibleArea") {
        if (values[0].asString() == "yes" || values[0].asString() == "no") {
            m_showBorder = values[0].asString() == "yes";
            return true;
        }
    } else if (propertyName == "mode") {
        if (values[0].asString() == "48k")
            setModel(ZM_48K);
        else if (values[0].asString() == "128k")
            setModel(ZM_128K);
        else if (values[0].asString() == "pentagon")
            setModel(ZM_PENTAGON);
        else
            return false;
        return true;
    } else if (propertyName == "colorMode") {
        if (values[0].asString() == "mono")
            m_colorMode = false;
        else if (values[0].asString() == "color")
            m_colorMode = true;
        else
            return false;
        return true;
    } else if (propertyName == "cpu") {
        m_cpu = static_cast<CpuZ80*>(g_emulation->findObject(values[0].asString()));
        return true;
    }

    return false;
}


string ZxRenderer::getPropertyStringValue(const string& propertyName)
{
    string res;

    res = EmuObject::getPropertyStringValue(propertyName);
    if (res != "")
        return res;

    if (propertyName == "visibleArea") {
        return m_showBorder ? "yes" : "no";
    } else if (propertyName == "crtMode") {
        return u8"256\u00D7192@50Hz" ;
    } else if (propertyName == "colorMode") {
        return m_colorMode ? "color" : "mono";
    }

    return "";
}


string ZxRenderer::getDebugInfo()
{
    uint64_t clocks = m_cpu->getClock();

    int ticksPerTState = g_emulation->getFrequency() / 3500000;

    int tState = (int64_t(clocks) - int64_t(m_curFrameClock)) / ticksPerTState;
    int scanLine = tState / 224;
    int pos = (tState + 223) % 224;


    stringstream ss;
    ss << "CRT:" << "\n";
    ss << "T-State:" << tState << "\n";
    ss << "L:" << scanLine;
    ss << " P:" << pos << "\n";
    return ss.str();
}


void ZxBdiAddrSpace::initConnections()
{
    AddrSpace::initConnections();
    m_bdiActiveOutput = registerOutput("bdiActive");
}


void ZxBdiAddrSpace::reset()
{
    m_bdiActive = false;
    m_bdiActiveOutput->setValue(0);
}


uint8_t ZxBdiAddrSpace::readByte(int addr)
{
    if (m_cpu->getM1Status()) {
        if (!m_bdiActive && addr >> 8 == 0x3D) {
            m_bdiActive = true;
            m_bdiActiveOutput->setValue(1);
        } else if (m_bdiActive && addr >= 0x4000) {
            m_bdiActive = false;
            m_bdiActiveOutput->setValue(0);
        }
    }

    return AddrSpace::readByte(addr);
}


bool ZxBdiAddrSpace::setProperty(const string& propertyName, const EmuValuesList& values)
{
    if (AddrSpace::setProperty(propertyName, values))
        return true;

    if (propertyName == "cpu") {
        m_cpu = static_cast<CpuZ80*>(g_emulation->findObject(values[0].asString()));
        return true;
    }
    return false;
}


void ZxBdiAddrSpace::activateBdi()
{
    m_bdiActive = false;
    m_bdiActiveOutput->setValue(0);
}


void ZxKeyboard::processKey(EmuKey key, bool isPressed)
{
    if (key == EK_NONE)
        return;

    int i, j;

    // Main matrix
    for (i = 0; i < 8; i++)
        for (j = 0; j < 5; j++)
            if (key == m_keyMatrix[i][j]) {
                goto found;
            }
    return;

    found:
    if (isPressed)
        m_keys[i] |= (1 << j);
    else
        m_keys[i] &= ~(1 << j);
}



void ZxKeyboard::setMatrixMask(uint8_t mask)
{
    mask = ~mask;

    uint8_t val = 0;
    for (int i = 0; i < 8; i++) {
        if (mask & 1)
            val |= m_keys[i];
        mask >>= 1;
    }

    m_dataOutput->setValue(~val);
}


EmuKey ZxKbdLayout::translateKey(PalKeyCode keyCode)
{
    if (keyCode == PK_LCTRL || keyCode == PK_RCTRL)
        return EK_CTRL;

    switch (keyCode) {
    case PK_F1:
        keyCode = PK_1;
        break;
    case PK_F2:
        keyCode = PK_2;
        break;
    case PK_F3:
        keyCode = PK_3;
        break;
    case PK_F4:
        keyCode = PK_5;
        break;
    case PK_F5:
        keyCode = PK_5;
        break;
    case PK_F6:
        keyCode = PK_6;
        break;
    case PK_F7:
        keyCode = PK_7;
        break;
    case PK_F8:
        keyCode = PK_8;
        break;
    case PK_F9:
        keyCode = PK_9;
        break;
    case PK_F10:
        keyCode = PK_0;
        break;
    default:
        break;
    }

    EmuKey key = translateCommonKeys(keyCode);
    if (key != EK_NONE)
        return key;

    return EK_NONE;
}


EmuKey ZxKbdLayout::translateUnicodeKey(unsigned unicodeKey, PalKeyCode keyCode, bool& shift, bool& lang, bool& ctrl)
{
    switch(keyCode) {
    case PK_UP:
        shift = true;
        return EK_7;
    case PK_DOWN:
        shift = true;
        return EK_6;
    case PK_LEFT:
        shift = true;
        return EK_5;
    case PK_RIGHT:
        shift = true;
        return EK_8;
    case PK_TAB:
        ctrl = true;
        return EK_SPACE;
    case PK_BSP:
        shift = true;
        return EK_0;
    default:
        break;
    }

    switch(unicodeKey) {
    case L'!':
        ctrl = true;
        return EK_1;
    case L'@':
        ctrl = true;
        return EK_2;
    case L'#':
        ctrl = true;
        return EK_3;
    case L'$':
        ctrl = true;
        return EK_4;
    case L'%':
        ctrl = true;
        return EK_5;
    case L'&':
        ctrl = true;
        return EK_6;
    case L'\'':
        ctrl = true;
        return EK_7;
    case L'(':
        ctrl = true;
        return EK_8;
    case L')':
        ctrl = true;
        return EK_9;
    case L'_':
        ctrl = true;
        return EK_0;
    case L'<':
        ctrl = true;
        return EK_R;
    case L'>':
        ctrl = true;
        return EK_T;
    case L';':
        ctrl = true;
        return EK_O;
    case L'\"':
        ctrl = true;
        return EK_P;
    case L'^':
        ctrl = true;
        return EK_H;
    case L'-':
        ctrl = true;
        return EK_J;
    case L'+':
        ctrl = true;
        return EK_K;
    case L'=':
        ctrl = true;
        return EK_L;
    case L':':
        ctrl = true;
        return EK_Z;
    case L'?':
        ctrl = true;
        return EK_C;
    case L'/':
        ctrl = true;
        return EK_V;
    case L'*':
        ctrl = true;
        return EK_B;
    case L',':
        ctrl = true;
        return EK_N;
    case L'.':
        ctrl = true;
        return EK_M;
    }

    return translateCommonUnicodeKeys(unicodeKey, shift, lang);
}


bool ZxKbdLayout::translateKeyEx(PalKeyCode keyCode, EmuKey &key1, EmuKey &key2)
{
    switch(keyCode) {
    case PK_UP:
        key1 = EK_SHIFT;
        key2 = EK_7;
        return true;
    case PK_DOWN:
        key1 = EK_SHIFT;
        key2 = EK_6;
        return true;
    case PK_LEFT:
        key1 = EK_SHIFT;
        key2 = EK_5;
        return true;
    case PK_RIGHT:
        key1 = EK_SHIFT;
        key2 = EK_8;
        return true;
    case PK_F12:
        key1 = EK_CTRL;
        key2 = EK_SPACE;
        return true;
    case PK_BSP:
        key1 = EK_SHIFT;
        key2 = EK_0;
        return true;
    case PK_COMMA:
        key1 = EK_CTRL;
        key2 = EK_N;
        return true;
    case PK_PERIOD:
        key1 = EK_CTRL;
        key2 = EK_M;
        return true;
    case PK_APOSTROPHE:
        key1 = EK_CTRL;
        key2 = EK_P;
        return true;
    case PK_SEMICOLON:
        key1 = EK_CTRL;
        key2 = EK_O;
        return true;
    case PK_SLASH:
        key1 = EK_CTRL;
        key2 = EK_V;
        return true;
    case PK_TILDE:
        key1 = EK_CTRL;
        key2 = EK_7;
        return true;
    case PK_MINUS:
        key1 = EK_CTRL;
        key2 = EK_J;
        return true;
    case PK_EQU:
        key1 = EK_CTRL;
        key2 = EK_L;
        return true;
    default:
        break;
    }

    return false;
}


bool ZxKbdLayout::processSpecialKeys(PalKeyCode keyCode, bool pressed)
{
    if (!pressed)
        return false;

    if (keyCode == PK_F11) {
        m_platform->reset();
        static_cast<Cpu8080Compatible*>(m_platform->getCpu())->setPC(0);
        return true;
    } else if (keyCode == PK_F12) {
        m_platform->reset();
        //static_cast<Cpu8080Compatible*>(m_platform->getCpu())->getIoAddrSpace()->writeByte(0xFFFD, );
        Cpu8080Compatible* cpu = static_cast<Cpu8080Compatible*>(m_platform->getCpu());
        g_emulation->exec((int64_t)cpu->getKDiv() * 6500000);

        Keyboard* kbd = m_platform->getKeyboard();

        for (int i = 0; i < 3; i++) {
            kbd->processKey(EK_SHIFT, true);
            kbd->processKey(EK_6, true);
            g_emulation->exec((int64_t)cpu->getKDiv() * 100000, true);
            kbd->processKey(EK_SHIFT, false);
            kbd->processKey(EK_6, false);
            g_emulation->exec((int64_t)cpu->getKDiv() * 350000, false);
        }

        // Press CR
        kbd->processKey(EK_CR, true);
        g_emulation->exec((int64_t)cpu->getKDiv() * 100000, true);
        kbd->processKey(EK_CR, false);

        g_emulation->exec((int64_t)cpu->getKDiv() * 6500000);

        AddressableDevice* as = cpu->getAddrSpace();
        as->writeByte(0xfff6, 0);
        as->writeByte(0xfff7, 0);
        cpu->setSP(0xfff6);

        cpu->setPC(0x3d00);
        return true;
    }
    return false;
}


bool ZxTapeInHook::hookProc()
{
    if (!m_isEnabled)
        return false;

    if (g_emulation->getWavReader()->isWavPlaying())
        return false;

    if (!m_file->isOpen())
        m_file->openFile();

    if (m_file->isCancelled())
        return false;

    CpuZ80* cpu = static_cast<CpuZ80*>(m_cpu);

    uint16_t addr = cpu->getIX();
    uint16_t len = cpu->getDE();
    bool verify = !(cpu->getAF2() & 1);
    uint8_t expectedFlag = cpu->getAF2() >> 8;

    uint16_t af = cpu->getAF2() & ~1; // clear C (error)

    if (m_file->isOpen() && (m_file->isTap() || m_file->isTzx()))
    {
        ZxTapePlayer* tapePlayer = dynamic_cast<ZxTapePlayer*>(m_file->getTapePlayer());
        if (tapePlayer) {
            const std::vector<uint8_t>* block = tapePlayer->getFlashBlock();
            if (!block)
                return false;

            // Flag mismatch: ROM skips the block and returns with C reset
            if ((*block)[0] != expectedFlag) {
                tapePlayer->completeFlashBlock();
            } else {
                int blockSize = block->size();
                if (len > blockSize - 2)
                    len = blockSize - 2;
                for (int i = addr; i < addr + len; i++)
                    if (!verify)
                        cpu->getAddrSpace()->writeByte(i, (*block)[i - addr + 1]);
                tapePlayer->completeFlashBlock();
                af |= 1; // set C (success)
                cpu->setIX((addr + len));
            }
        } else if (!m_file->isEof()) {
            int blockSize = m_file->advanceToNextBlock();
            // Flag mismatch: the rest of the block is skipped by the next advanceToNextBlock()
            if (blockSize >= 2 && m_file->readByte() == expectedFlag) {
                if (len > blockSize - 2)
                    len = blockSize - 2;
                for (int i = addr; i < addr + len; i++) {
                    uint8_t inByte = m_file->readByte();
                    if (!verify)
                        cpu->getAddrSpace()->writeByte(i, inByte);
                }
                m_file->readByte(); // CS
                af |= 1; // set C (success)
                cpu->setIX((addr + len));
            }
        }
    }

    cpu->setAF((af));

    static_cast<Cpu8080Compatible*>(m_cpu)->ret();

    if (!m_file->getTapePlayer() && m_file->isEof())
        m_file->closeFile();

    return true;
}


bool ZxTapeOutHook::hookProc()
{
    if (!m_isEnabled || (m_hasSignature && !checkSignature()))
        return false;

    if (m_file->isCancelled())
        return false;

    if (!m_file->isOpen())
        m_file->openFile();

    if (m_file->isCancelled())
        return false;

    CpuZ80* cpu = static_cast<CpuZ80*>(m_cpu);

    uint16_t addr = cpu->getIX();
    uint16_t len = cpu->getDE();

    m_file->writeByte((len + 2) & 0xFF);
    m_file->writeByte((len + 2) >> 8);

    m_file->writeByte(cpu->getAF() >> 8);

    uint8_t cs = 0;

    for (unsigned i = 0; i < len; i++) {
        uint8_t bt = cpu->getAddrSpace()->readByte(addr + i);
        m_file->writeByte(bt);
        cs ^= bt;
    }

    m_file->writeByte(cs);

    cpu->ret();

    return true;
}


bool ZxFileLoader::loadFile(const std::string& fileName, bool /*run*/)
{
    int fileSize;
    uint8_t* buf = palReadFile(fileName, fileSize, false);
    if (!buf)
        return false;

    auto periodPos = fileName.find_last_of(".");
    string ext = periodPos != string::npos ? fileName.substr(periodPos) : fileName;
    transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
    if (ext == ".sna") {
        bool res = loadSna(buf, fileSize);
        delete buf;
        return res;
    }

    TapeFileParser parser(buf, fileSize);

    auto fileFormat = parser.getFormat();

    if (fileFormat != TapeFileParser::Format::MF_TZX && fileFormat != TapeFileParser::Format::MF_TAP)
        return false;

    m_platform->reset();
    CpuZ80* cpu = dynamic_cast<CpuZ80*>(m_platform->getCpu());

    g_emulation->exec(int64_t(cpu->getKDiv()) * 6500000, true);

    Keyboard* kbd = m_platform->getKeyboard();

    // Press J
    kbd->processKey(EK_J, true);
    g_emulation->exec((int64_t)cpu->getKDiv() * 100000, true);
    kbd->processKey(EK_J, false);
    g_emulation->exec((int64_t)cpu->getKDiv() * 100000, true);

    // Press SS
    kbd->processKey(EK_CTRL, true);

    // Press P twice
    for (int i = 0; i < 2; i++) {
        kbd->processKey(EK_P, true);
        g_emulation->exec((int64_t)cpu->getKDiv() * 300000, true);
        kbd->processKey(EK_P, false);
        g_emulation->exec((int64_t)cpu->getKDiv() * 300000, true);
    }

    // Release SS
    kbd->processKey(EK_CTRL, false);

    if (!m_tapeRedirector)
        return false;

    m_tapeRedirector->assignFile(fileName, "r");
    m_tapeRedirector->openFile();
    m_tapeRedirector->assignFile("", "r");

    // Press CR
    kbd->processKey(EK_CR, true);
    g_emulation->exec((int64_t)cpu->getKDiv() * 100000, true);
    kbd->processKey(EK_CR, false);

    return true;
}


static uint16_t wordAt(uint8_t* data)
{
    uint8_t lo = *data++;
    return lo + (*data << 8);
}

bool ZxFileLoader::loadSna(uint8_t* data, int len)
{
    bool sna128Mode = false;
    if (len == 131103 || len == 147487)
        sna128Mode = true;
    else if (len != 49179)
        return false;

    m_platform->reset();

    CpuZ80* cpu = dynamic_cast<CpuZ80*>(m_platform->getCpu());
    ZxPorts* ports = static_cast<ZxPorts*>(cpu->getIoAddrSpace());
    AddressableDevice* as = cpu->getAddrSpace();

    bool cur128kMode = ports->is128kMode();

    cpu->setI(data[0]);
    cpu->setHL2(wordAt(data + 1));
    cpu->setDE2(wordAt(data + 3));
    cpu->setBC2(wordAt(data + 5));
    cpu->setAF2(wordAt(data + 7));
    cpu->setHL(wordAt(data + 9));
    cpu->setDE(wordAt(data + 11));
    cpu->setBC(wordAt(data + 13));
    cpu->setIY(wordAt(data + 15));
    cpu->setIX(wordAt(data + 17));
    cpu->setIFF(data[19] & 4);
    cpu->setR(data[20]);
    cpu->setAF(wordAt(data + 21));
    cpu->setSP(wordAt(data + 23));
    cpu->setIM(data[25]);

    int borderColor = data[26] & 7;
    static_cast<ZxRenderer*>(m_platform->getRenderer())->setBorderColor(borderColor);

    if (cur128kMode)
        ports->writeByte(0x7ffd, sna128Mode ? data[49181] : 0x10);

    for (int i = 0; i < 0xC000; i++)
        as->writeByte(0x4000 + i, data[27 + i]);

    if (sna128Mode) {
        cpu->setPC(wordAt(data + 49179));
        uint8_t portFd = data[49181];
        bool trdos = data[49182];

        bool banks[8] = { false, false, true, false, false, true, false, false };
        banks[portFd & 7] = true;

        if (cur128kMode) {
            int ofs = 49183;
            for (int i = 0; i <= 7; i++) {
                if (!banks[i]) {
                    ports->writeByte(0x7ffd, i);
                    for (int i = 0; i < 0x4000; i++)
                        as->writeByte(0xC000 + i, data[ofs + i]);
                    ofs += 0x4000;
                }
            }
            ports->writeByte(0x7ffd, portFd);
            if (trdos)
                static_cast<ZxBdiAddrSpace*>(as)->activateBdi();
        }
    } else {
        uint16_t sp = cpu->getSP();
        uint16_t pc = as->readByte(sp) + (as->readByte(sp + 1) << 8);
        cpu->setSP(sp + 2);
        cpu->setPC(pc);
    }

    return true;
}


bool ZxFileLoader::setProperty(const std::string& propertyName, const EmuValuesList& values)
{
    if (FileLoader::setProperty(propertyName, values))
        return true;

    return false;
}


bool ZxVidMemAdapter::setProperty(const string& propertyName, const EmuValuesList& values)
{
    if (AddressableDevice::setProperty(propertyName, values))
        return true;

    if (propertyName == "renderer") {
        m_renderer = static_cast<ZxRenderer*>(g_emulation->findObject(values[0].asString()));
        return true;
    } else if (propertyName == "mem") {
        m_mem = static_cast<AddressableDevice*>(g_emulation->findObject(values[0].asString()));
        return true;
    } else if (propertyName == "screenPage" /*&& m_supportsTags*/ && values[0].isInt()) {
        m_screenPage = values[0].asInt();
        return true;
    }

    return false;
}


void ZxVidMemAdapter::writeByte(int addr, uint8_t value)
{
    m_renderer->vidMemWriteNotify(m_screenPage);
    m_mem->writeByte(addr, value);
}


void ZxContention::initConnections()
{
    CpuContention::initConnections();

    REG_INPUT("highBank", ZxContention::setHighBankContended);
}


bool ZxContention::setProperty(const string& propertyName, const EmuValuesList& values)
{
    if (CpuContention::setProperty(propertyName, values))
        return true;

    if (propertyName == "renderer") {
        m_renderer = static_cast<ZxRenderer*>(g_emulation->findObject(values[0].asString()));
        return true;
    }

    return false;
}


bool ZxContention::isContended(uint16_t addr)
{
    return (addr & 0xC000) == 0x4000 || ((addr & 0xC000) == 0xC000 && m_highBankContended);
}


int ZxContention::getMemContention(uint16_t addr, uint64_t clock)
{
    return isContended(addr) ? m_renderer->getContentionDelay(clock) : 0;
}


int ZxContention::getIoContention(uint16_t port, uint64_t clock)
{
    // Patterns by high byte (C - contended, N - not) and low bit (0 - ULA port):
    // C/0: C:1, C:3; C/1: C:1 x4; N/0: N:1, C:3; N/1: N:4
    unsigned ticksPerTState = m_renderer->getTicksPerTState();
    bool highContended = isContended(port);
    bool ulaPort = !(port & 1);
    int t = 0;

    if (highContended || ulaPort) {
        if (highContended)
            t += m_renderer->getContentionDelay(clock);
        t += 1;
        if (ulaPort) {
            t += m_renderer->getContentionDelay(clock + t * ticksPerTState);
            t += 3;
        } else {
            for (int i = 0; i < 3; i++) {
                t += m_renderer->getContentionDelay(clock + t * ticksPerTState);
                t += 1;
            }
        }
    } else
        t = 4;

    return t - 4;
}


/*void ZxCpuWaits::initConnections()
{
    CpuWaits::initConnections();

    REG_INPUT("int", ZxCpuWaits::setInt);
}


int ZxCpuWaits::getCpuWaitStates(int memTag, int opcode, int normalClocks)
{
    static const int waits[8] = {6, 5, 4, 3, 2, 1, 0, 0};

    if (memTag || (opcode & 0xC7FF) == 0x41ED) {
        // OUT (c), r
        int kDiv = g_emulation->getFrequency() / 3500000; // !!! 2do: replace with cpu->freq
        //int outTime = (g_emulation->getCurClock() - m_lastIntTime) / kDiv + 12 - 2;
        int outTime = (g_emulation->getCurClock() - m_lastIntTime) / kDiv + 1;

        int scanLine = outTime / 224;
        if (scanLine < 64 || scanLine >= 256)
            return 0;

        int linePos = outTime % 224;

        if (linePos > 127)
            return 0;

        return waits[linePos % 8];
    }

    return 0;
}


void ZxCpuWaits::setInt(int)
{
    m_lastIntTime = g_emulation->getCurClock();
}*/



// "Byte" ZX Spectrum clone

#include "Pit8253.h"

void BytePorts::writeByte(int addr, uint8_t value)
{
    if (m_pit && ((addr & 0x15) == 0x04))
        m_pit->writeByte((addr >> 5) & 3, value);
    else
        ZxPorts::writeByte(addr, value);
}


uint8_t BytePorts::readByte(int addr)
{
    if (m_pit && ((addr & 0x15) == 0x04))
        return m_pit->readByte(addr >> 4);
    else
        return ZxPorts::readByte(addr);
}


bool BytePorts::setProperty(const std::string &propertyName, const EmuValuesList &values)
{
    if (ZxPorts::setProperty(propertyName, values))
        return true;

    if (propertyName == "pit") {
        m_pit = static_cast<Pit8253*>(g_emulation->findObject(values[0].asString()));
        return true;
    }
    return false;
}


bool ByteTapeInHook::hookProc()
{
    if (!m_isEnabled)
        return false;

    if (g_emulation->getWavReader()->isWavPlaying())
        return false;

    if (!m_file->isOpen())
        m_file->openFile();

    if (m_file->isCancelled())
        return false;

    CpuZ80* cpu = static_cast<CpuZ80*>(m_cpu);

    uint16_t addr = cpu->getIX();

    if (m_file->isOpen() && (m_file->isTap() || m_file->isTzx()))
    {
        ZxTapePlayer* tapePlayer = dynamic_cast<ZxTapePlayer*>(m_file->getTapePlayer());
        if (tapePlayer) {
            const std::vector<uint8_t>* block = tapePlayer->getFlashBlock();
            if (!block)
                return false;

            int blockSize = block->size();

            // ЦЕРИКОПИК algorythm
            uint8_t first = (*block)[0];
            uint8_t seed = cpu->getAddrSpace()->readByte(0xfea3);

            for (int i = 0; i < blockSize - 1; i++) {
                uint8_t bt = (*block)[i + 1];
                cpu->getAddrSpace()->writeByte(addr++, ((bt ^ 0x87) + seed) ^ first);
            }

            tapePlayer->completeFlashBlock();
            cpu->setIX(addr);
        } else if (!m_file->isEof()) {
            int blockSize = m_file->advanceToNextBlock();

            // ЦЕРИКОПИК algorythm
            uint8_t first = m_file->readByte();
            uint8_t seed = cpu->getAddrSpace()->readByte(0xfea3);

            for (int i = 0; i < blockSize - 1; i++) {
                uint8_t bt = m_file->readByte();
                cpu->getAddrSpace()->writeByte(addr++, ((bt ^ 0x87) + seed) ^ first);
            }

            cpu->setIX(addr);
        }
    }

    static_cast<Cpu8080Compatible*>(m_cpu)->ret();

    if (!m_file->getTapePlayer() && m_file->isEof())
        m_file->closeFile();

    return true;
}
