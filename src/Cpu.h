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

#ifndef CPU_H
#define CPU_H

//#include <vector>
#include <list>
#include <map>

#include "EmuObjects.h"


class CpuHook;
class CpuWaits;
class CpuCycleWaits;
class CpuContention;
class PlatformCore;
class DataBreakpoint;


// Decides when a requested debug step is over (e.g. step out); called after
// every instruction while the step is in progress
class CpuStepFilter
{
    public:
        virtual ~CpuStepFilter() {}
        virtual bool isStepDone() = 0;
};


// Why a CPU has stopped the emulation in the debugger by itself
enum CpuStopReason {
    CSR_NONE,
    CSR_STEP,       // a requested debug step is done
    CSR_HALT,       // HLT with debugOnHalt
    CSR_ILLEGAL     // illegal instruction with debugOnIllegalCmd
};


class Cpu : public ActiveDevice
{
    public:
        enum CpuType {
            CPU_8080,
            CPU_Z80,
            CPU_6502
        };

        Cpu();
        virtual ~Cpu();

        virtual CpuType getType() = 0;

        bool setProperty(const std::string& propertyName, const EmuValuesList& values) override;
        std::string getPropertyStringValue(const std::string& propertyName) override;
        //std::string getDebugInfo() override;

        void attachAddrSpace(AddressableDevice* as);
        void attachIoAddrSpace(AddressableDevice* as);
        void attachCore(PlatformCore* core);
        void setStartAddr(unsigned addr) {m_startAddr = addr;}

        //virtual int doInstruction() = 0;
        virtual void interrupt(int) {}
        virtual void hrq(int) {}

        virtual void addHook(CpuHook* hook);
        virtual void removeHook(CpuHook* hook);
        void disableHooks() {m_hooksDisabled = true;}
        void enableHooks() {m_hooksDisabled = false;}

        // Stops in the debugger after the current instruction or, with a filter,
        // after the instruction the filter accepts
        void debugStepRequest(CpuStepFilter* filter = nullptr) {m_stepReq = true; m_stepFilter = filter;}
        void cancelDebugStep() {m_stepReq = false; m_stepFilter = nullptr;}

        // The reason of the CPU's own stop request since the last call (CSR_NONE if none)
        CpuStopReason takeDebugStopReason() {CpuStopReason r = m_stopReason; m_stopReason = CSR_NONE; return r;}

        // Lets execution leave the address when the debugger resumes: breakpoints
        // at it are not checked (and not counted) for the next instruction
        void skipBreakpointsOnce(uint16_t addr) {m_bpSkipAddr = m_hookArray[addr] ? addr : -1;}

        // Cycle, relative to the start of the current instruction, at which the ongoing
        // M-cycle begins (nominal, w/o waits); 0 if no instruction is being executed
        virtual int getCurMCycleTState() {return 0;}
        // CPU clock at the start of the ongoing M-cycle, including waits and contention
        // already applied during the instruction (they are added to m_curClock)
        uint64_t getCurMCycleClock() {return m_curClock + uint64_t(m_kDiv) * getCurMCycleTState();}

        AddressableDevice* getAddrSpace() {return m_addrSpace;}
        AddressableDevice* getIoAddrSpace() {return m_ioAddrSpace;}

        // Data breakpoints — fired on as_input/as_output.
        void addDataBreakpoint(DataBreakpoint* dbp);
        void removeDataBreakpoint(DataBreakpoint* dbp);
        inline bool checkDataBreakpoint(uint16_t addr, bool isWrite);

        // Port breakpoints — fired on io_input/io_output.
        void addPortBreakpoint(DataBreakpoint* dbp);
        void removePortBreakpoint(DataBreakpoint* dbp);
        inline bool checkPortBreakpoint(uint16_t port, bool isWrite);

    protected:
        int as_input(int addr);
        void as_output(int addr, int value);
        void endContention() {if (m_contention) applyEndContention();}

        AddressableDevice* m_addrSpace = nullptr;
        AddressableDevice* m_ioAddrSpace = nullptr;
        PlatformCore* m_core = nullptr;
        unsigned m_startAddr = 0;

        std::vector<CpuHook*> m_hookVector;
        std::list<CpuHook*>* m_hookArray[65536];
        int m_nHooks = 0;
        bool m_hooksDisabled = false;
        int m_bpSkipAddr = -1; // see skipBreakpointsOnce()
        bool processHooks(std::list<CpuHook*>* hookList);

        // Several breakpoints (of different kinds) may share one address
        std::multimap<uint16_t, DataBreakpoint*> m_dataBpMap;
        bool m_hasDataBreakpoints = false;
        std::multimap<uint16_t, DataBreakpoint*> m_portBpMap;
        bool m_hasPortBreakpoints = false;
        static void removeBreakpointFromMap(std::multimap<uint16_t, DataBreakpoint*>& bpMap, DataBreakpoint* dbp);

        bool m_stepReq = false;
        CpuStepFilter* m_stepFilter = nullptr;
        void onDebugStep();
        // Stops the emulation in the debugger for the reason
        void debugStop(CpuStopReason reason);
        CpuStopReason m_stopReason = CSR_NONE;

        bool m_debugOnHalt = false;
        bool m_debugOnIllegalCmd = false;

        CpuWaits* m_waits = nullptr;
        CpuCycleWaits* m_cycleWaits = nullptr;
        CpuContention* m_contention = nullptr;

    private:
        void applyEndContention();
};


class Cpu8080Compatible : public Cpu
{
    public:
        virtual void intRst(int vect) = 0;
        virtual void intCall(uint16_t addr) = 0;
        virtual void ret() = 0;

        void hrq(int ticks) override;

        virtual uint16_t getPC() = 0;

    public:
        virtual uint16_t getBC() = 0;
        virtual uint16_t getDE() = 0;
        virtual uint16_t getHL() = 0;
        virtual uint16_t getSP() = 0;
        virtual uint16_t getAF() = 0;

        /*virtual int getA() = 0;
        virtual int getB() = 0;
        virtual int getC() = 0;
        virtual int getD() = 0;
        virtual int getE() = 0;
        virtual int getH() = 0;
        virtual int getL() = 0;*/

        virtual void setBC(uint16_t value) = 0;
        virtual void setDE(uint16_t value) = 0;
        virtual void setHL(uint16_t value) = 0;
        virtual void setSP(uint16_t value) = 0;
        virtual void setPC(uint16_t value) = 0;
        virtual void setAF(uint16_t value) = 0;
        virtual void setIFF(bool iff) = 0;
        //virtual void exec(int nCmds) = 0;

        virtual bool getInte() = 0;
        virtual bool checkForStackOperation() = 0;
        //virtual bool getM1Status() = 0; // not implemented yet

    protected:
        int io_input(int port);
        void io_output(int port, int value);

};

#endif // CPU_H
