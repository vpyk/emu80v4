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

#ifndef ZX_H
#define ZX_H

#include "AddrSpace.h"
#include "CrtRenderer.h"
#include "PlatformCore.h"
#include "Keyboard.h"
#include "FileLoader.h"
#include "CpuHook.h"
#include "CpuWaits.h"
#include "MouseDevice.h"

class GeneralSoundSource;
class CpuZ80;

enum ZxModel {
    ZM_48K,
    ZM_128K,
    ZM_PENTAGON
};

class ZxRenderer : public CrtRenderer, public IActive
{
    const uint32_t zxPalette[16] = {
        0x000000, 0x0000c0, 0xc00000, 0xc000c0, 0x00c000, 0x00c0c0, 0xc0c000, 0xc0c0c0,
        0x000000, 0x0000ff, 0xff0000, 0xff00ff, 0x00ff00, 0x00ffff, 0xffff00, 0xffffff
    };

public:
        ZxRenderer();
        ~ZxRenderer();

        void renderFrame() override;

        void toggleColorMode() override;
        void toggleCropping() override;

        void initConnections() override;

        bool setProperty(const std::string& propertyName, const EmuValuesList& values) override;
        std::string getPropertyStringValue(const std::string& propertyName) override;
        std::string getDebugInfo() override;

        // derived from ActiveDevice
        void operate() override;

        void setBorderColor(uint8_t color);
        void setScreenPage(int screenPage);

        void vidMemWriteNotify(int screenPage);
        bool frameToScreen(int fx, int fy, int& x, int& row);

        // ULA delay in T-states for a contended cycle starting at the given clock
        int getContentionDelay(uint64_t clock);
        // Byte fetched by the ULA from the screen memory during the ongoing CPU M-cycle
        // (floating bus), 0xFF outside of the screen fetch
        uint8_t getFloatingBusValue();
        unsigned getTicksPerTState() {return m_ticksPerTState;}

        static EmuObject* create(const EmuValuesList&) {return new ZxRenderer();}

    private:
        CpuZ80* m_cpu = 0;

        const uint8_t* m_screenMemory[2] = {nullptr, nullptr};
        int m_screenPage = 0;
        bool m_showBorder = false;
        bool m_colorMode = true;
        uint8_t m_borderColor = 0;
        int m_flashCnt = 0;

        ZxModel m_model = ZM_128K;
        int m_lineTStates = 228;
        int m_linePixels = 456;
        int m_visibleScanLine = 63;
        int m_scanLines = 311;
        int m_bias = 0;
        int m_vOffset = 23;

        EmuOutput* m_intOutput = nullptr;

        unsigned m_ticksPerTState;
        uint64_t m_curFrameClock = 0;
        int m_curScanLine = 0;
        int m_curFrameTState = 0;

        bool m_intActive = false;

        uint32_t* m_fullFrame = nullptr;

        uint8_t m_savedBt = 0;
        uint8_t m_savedAttr = 0;
        uint8_t m_ulaBytes[192][64] = {};

        void advanceTo(uint64_t clocks);
        void advanceToBusAccess();

        int getUlaStart();
        int getUlaFetchStart();
        int getFrameTState(uint64_t clock);
        void drawLine(int line, int fromTState, int toTState);
        void drawScreenByte(uint32_t* pixels, uint8_t bitmap, uint8_t attr, int first, int last);

        void setModel(ZxModel model);
};


// Kempston Mouse: free-running 8-bit X/Y counters and active-low buttons.
// Ports: FADFh buttons (D0 right, D1 left, D2 middle), FBDFh X, FFDFh Y (upward).
// Wheel extension (wheel = yes): FADFh D4-D7 hold a free-running 4-bit wheel counter,
// D3 = 1; 1111 after reset, scrolling away from the user increments it.
// Properties (see MouseDevice): crtRenderer, relative (default yes), scale (default 1),
// activityTimeout (default 1000), wheel (default no).
class KempstonMouse : public MouseDevice
{
    public:
        KempstonMouse();

        void reset() override;
        bool setProperty(const std::string& propertyName, const EmuValuesList& values) override;
        std::string getPropertyStringValue(const std::string& propertyName) override;

        uint8_t readByte(int reg);

        static EmuObject* create(const EmuValuesList&) {return new KempstonMouse();}

    protected:
        bool frameToMouse(int fx, int fy, int& x, int& y) override;
        void onMove(int dx, int dy) override;
        void onWheel(int steps) override;
        std::string getMouseInfoExt() override;

    private:
        ZxRenderer* m_renderer = nullptr;
        uint8_t m_x = 0;
        uint8_t m_y = 0;
        bool m_wheelEnabled = false;
        uint8_t m_wheel = 0x0F; // FADFh upper nibble, 1111 after reset
};


class ZxCore : public PlatformCore
{
    public:
        bool setProperty(const std::string& propertyName, const EmuValuesList& values) override;

        void initConnections() override;

        void draw() override;

        void attachCrtRenderer(CrtRenderer* crtRenderer);

        static EmuObject* create(const EmuValuesList&) {return new ZxCore();}

    private:
        CrtRenderer* m_crtRenderer = nullptr;
        void setInt(bool state);

        void setZxModel(ZxModel model);
};


class Psg3910;
class Fdc1793;
class Register;
class GsPorts;

class ZxPorts : public AddressableDevice
{
public:
    void reset() override;

    void initConnections() override;

    void writeByte(int addr, uint8_t value) override;
    uint8_t readByte(int addr) override;

    bool setProperty(const std::string& propertyName, const EmuValuesList& values) override;

    bool is128kMode() { return m_128kMode; }

    static EmuObject* create(const EmuValuesList&) {return new ZxPorts();}

private:
    int m_kbdMatrixData = 0;

    AddressableDevice* m_ay = nullptr;
    KempstonMouse* m_mouse = nullptr;

    GsPorts* m_gs = nullptr;

    Fdc1793* m_fdc = nullptr;
    Register* m_fddRegister = nullptr;
    bool m_bdiActive = false;

    EmuOutput* m_kbdMaskOutput = nullptr;
    EmuOutput* m_portFEOutput = nullptr;
    EmuOutput* m_port7FFDOutput = nullptr;

    bool m_128kMode = true;

    ZxRenderer* m_renderer = nullptr; // floating bus source, unattached ports read as FFh if not set

    uint8_t getUnattachedPortValue();
    void setKbdMatrixData(int data);
    void setBdiActive(int active) {m_bdiActive = active;}
};


class CpuZ80;

class ZxBdiAddrSpace : public AddrSpace
{
public:
    ZxBdiAddrSpace() : m_bdiActive(false) {}

    void initConnections() override;

    void reset() override;
    uint8_t readByte(int addr) override;

    bool setProperty(const std::string& propertyName, const EmuValuesList& values) override;

    void activateBdi();

    static EmuObject* create(const EmuValuesList&) {return new ZxBdiAddrSpace();}

private:
    CpuZ80* m_cpu = nullptr;

    bool m_bdiActive = false;

    EmuOutput* m_bdiActiveOutput = nullptr;
};


class ZxKeyboard : public Keyboard
{
    public:
        ZxKeyboard();

        void resetKeys() override;
        void processKey(EmuKey key, bool isPressed) override;

        void initConnections() override;

        static EmuObject* create(const EmuValuesList&) {return new ZxKeyboard();}

    private:
        const EmuKey m_keyMatrix[8][5] = {
            { EK_SHIFT, EK_Z,    EK_X,  EK_C,  EK_V},
            { EK_A,     EK_S,    EK_D,  EK_F,  EK_G},
            { EK_Q,     EK_W,    EK_E,  EK_R,  EK_T},
            { EK_1,     EK_2,    EK_3,  EK_4,  EK_5},
            { EK_0,     EK_9,    EK_8,  EK_7,  EK_6},
            { EK_P,     EK_O,    EK_I,  EK_U,  EK_Y},
            { EK_CR,    EK_L,    EK_K,  EK_J,  EK_H},
            { EK_SPACE, EK_CTRL, EK_M,  EK_N,  EK_B}
        };

        uint8_t m_keys[8];
        uint8_t m_mask = 0;

        EmuOutput* m_dataOutput = nullptr;
        void setMatrixMask(uint8_t mask);
};


class ZxKbdLayout : public KbdLayout
{
    public:
        ZxKbdLayout() {m_separateRusLat = true;}

        static EmuObject* create(const EmuValuesList&) {return new ZxKbdLayout();}

    protected:
        EmuKey translateKey(PalKeyCode keyCode) override;
        EmuKey translateUnicodeKey(unsigned unicodeKey, PalKeyCode key, bool& shift, bool& lang, bool& ctrl) override;
        bool translateKeyEx(PalKeyCode keyCode, EmuKey& key1, EmuKey& key2) override;

        bool processSpecialKeys(PalKeyCode keyCode, bool pressed) override;
};


class ZxTapeInHook : public CpuHook
{
public:
    ZxTapeInHook(uint16_t addr) : CpuHook(addr) {}

    bool hookProc() override;

    static EmuObject* create(const EmuValuesList& parameters) {return parameters[0].isInt() ? new ZxTapeInHook(parameters[0].asInt()) : nullptr;}
};


class ZxTapeOutHook : public CpuHook
{
public:
    ZxTapeOutHook(uint16_t addr) : CpuHook(addr) {}

    bool hookProc() override;

    static EmuObject* create(const EmuValuesList& parameters) {return parameters[0].isInt() ? new ZxTapeOutHook(parameters[0].asInt()) : nullptr;}
};


class ZxFileLoader : public FileLoader
{
    public:
        ZxFileLoader() {m_multiblockAvailable = true;}

        bool loadFile(const std::string& fileName, bool run = false) override;
        bool loadSna(uint8_t* data, int len);

        bool setProperty(const std::string& propertyName, const EmuValuesList& values) override;

        static EmuObject* create(const EmuValuesList&) {return new ZxFileLoader();}
};


class ZxVidMemAdapter : public AddressableDevice
{
public:
    void writeByte(int addr, uint8_t value) override;
    uint8_t readByte(int addr) override {return m_mem->readByte(addr);}

    bool setProperty(const std::string& propertyName, const EmuValuesList& values) override;

    static EmuObject* create(const EmuValuesList&) {return new ZxVidMemAdapter();}

private:
    AddressableDevice* m_mem = nullptr;
    ZxRenderer* m_renderer = nullptr;

    int m_screenPage = 0;
};


// Contended memory and I/O of the original ZX Spectrum 48K/128K ULA
class ZxContention : public CpuContention
{
public:
    void initConnections() override;

    bool setProperty(const std::string& propertyName, const EmuValuesList& values) override;

    int getMemContention(uint16_t addr, uint64_t clock) override;
    int getIoContention(uint16_t port, uint64_t clock) override;

    static EmuObject* create(const EmuValuesList&) {return new ZxContention();}

private:
    ZxRenderer* m_renderer = nullptr;
    bool m_highBankContended = false; // odd 128K bank at C000-FFFF

    bool isContended(uint16_t addr);
    void setHighBankContended(int bank) {m_highBankContended = bank & 1;}
};


/*class ZxCpuWaits : public CpuWaits
{
public:
    void initConnections() override;

    int getCpuWaitStates(int, int, int normalClocks) override;

    static EmuObject* create(const EmuValuesList&) {return new ZxCpuWaits();}

private:
    uint64_t m_lastIntTime = 0;

    void setInt(int);
};*/



// "Byte" ZX Spectrum clone

class Pit8253;

class BytePorts : public ZxPorts
{
public:
    void writeByte(int addr, uint8_t value) override;
    uint8_t readByte(int addr) override;

    bool setProperty(const std::string& propertyName, const EmuValuesList& values) override;

    static EmuObject* create(const EmuValuesList&) {return new BytePorts();}

private:
    Pit8253* m_pit = nullptr;
};


class ByteTapeInHook : public ZxTapeInHook
{
public:
    ByteTapeInHook(uint16_t addr) : ZxTapeInHook(addr) {}

    bool hookProc() override;

    static EmuObject* create(const EmuValuesList& parameters) {return parameters[0].isInt() ? new ByteTapeInHook(parameters[0].asInt()) : nullptr;}
};


#endif // ZX_H
