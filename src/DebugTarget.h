/*
 *  Emu80 v. 4.x
 *  © Viktor Pykhonin <pyk@mail.ru>, 2026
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

#ifndef DEBUGTARGET_H
#define DEBUGTARGET_H

#include <string>

#include "EmuObjects.h"
#include "Breakpoints.h"

class Cpu;
class Cpu8080Compatible;
class CpuZ80;
class Cpu6502;


// A debugger read may go through several address spaces before reaching a
// device. Let read-sensitive registers distinguish it from a CPU bus cycle.
class DebugReadScope
{
    public:
        DebugReadScope() {++s_depth;}
        DebugReadScope(const DebugReadScope&) = delete;
        DebugReadScope& operator=(const DebugReadScope&) = delete;
        ~DebugReadScope() {--s_depth;}
        static bool active() {return s_depth != 0;}

    private:
        inline static thread_local unsigned s_depth = 0;
};


inline uint8_t debugReadByte(AddressableDevice* device, int addr)
{
    DebugReadScope scope;
    return device->readByte(addr);
}


// Register groups, for front-ends to lay out registers
enum DebugRegGroup {
    DRG_MAIN,       // main registers, PC, SP
    DRG_ALT,        // alternate register set
    DRG_SPECIAL,    // interrupt state, refresh register etc.
    DRG_FLAG        // single flags (bits of a flag register)
};


struct DebugRegInfo {
    const char* id;     // lower case identifier: "af", "pc", "af2", "ix", "z"...
    const char* name;   // display name: "AF", "PC", "AF'", "IX", "Z"...
    int bits;           // 16, 8, 2, 1 (flags)
    DebugRegGroup group;
};


// Control flow kind of an instruction, for step over and step out
enum InstrFlow {
    IFL_NORMAL,
    IFL_CALL,       // call-like: step over runs until the next instruction
    IFL_RETURN      // return (possibly conditional)
};


struct DisasmInstr {
    int length;
    std::string text;
    InstrFlow flow;
};


// Debugger view of a CPU: registers, PC/SP, its address space, disassembler and
// supported breakpoint types. Front-ends use it to show any supported CPU with the
// same code. Each target has an id (0 for the platform CPU) to allow several CPUs
// per platform later.
class CpuDebugTarget
{
public:
    CpuDebugTarget(Cpu* cpu, int id) : m_cpu(cpu), m_id(id) {}
    virtual ~CpuDebugTarget() {}

    // Creates the target for a CPU; nullptr if the CPU is not supported by the debugger
    static CpuDebugTarget* create(Cpu* cpu, int id = 0);

    int getId() {return m_id;}
    Cpu* getCpu() {return m_cpu;}
    virtual const char* getCpuName() = 0; // "8080", "z80"

    // Registers
    virtual int getRegCount() = 0;
    virtual const DebugRegInfo& getRegInfo(int index) = 0;
    virtual unsigned getReg(int index) = 0;
    virtual void setReg(int index, unsigned value) = 0;
    int findReg(const std::string& id); // -1 if not found

    virtual uint16_t getPC() = 0;
    virtual void setPC(uint16_t value) = 0;
    virtual uint16_t getSP() = 0;

    // Stack view: the address of the top stack item and the item size in bytes
    // (a CPU with an empty descending stack, like 6502, has its top item above SP),
    // the address after the stack area (0x10000 - up to the end of the address space)
    virtual uint16_t getStackTop() {return getSP();}
    virtual int getStackItemSize() {return 2;}
    virtual unsigned getStackEnd() {return 0x10000;}
    // The return address stored at a stack address: the little-endian word by default
    virtual uint16_t getReturnAddr(uint16_t stackAddr);

    // CPU address space
    uint8_t readMem(uint16_t addr);
    void writeMem(uint16_t addr, uint8_t value);

    // Disassembler. A target may support several syntaxes (e.g. 8080 code in Z80
    // mnemonics); syntax 0 is the native one.
    virtual int getDisasmSyntaxCount() {return 1;}
    virtual const char* getDisasmSyntaxName(int syntax) = 0;
    virtual void disassemble(uint16_t addr, DisasmInstr& instr, int syntax = 0) = 0;
    int getInstrLength(uint16_t addr);
    // Fast check without disassembling, used after every instruction in step out
    virtual bool isReturn(uint16_t addr) = 0;

    virtual bool supportsBreakpoint(BreakpointType type);

protected:
    Cpu* m_cpu;
    int m_id;
};


// 8080 and Z80
class Cpu8080DebugTarget : public CpuDebugTarget
{
public:
    Cpu8080DebugTarget(Cpu8080Compatible* cpu, int id);

    const char* getCpuName() override;

    int getRegCount() override;
    const DebugRegInfo& getRegInfo(int index) override;
    unsigned getReg(int index) override;
    void setReg(int index, unsigned value) override;

    uint16_t getPC() override;
    void setPC(uint16_t value) override;
    uint16_t getSP() override;

    int getDisasmSyntaxCount() override {return m_z80 ? 1 : 2;}
    const char* getDisasmSyntaxName(int syntax) override;
    void disassemble(uint16_t addr, DisasmInstr& instr, int syntax = 0) override;
    bool isReturn(uint16_t addr) override;

private:
    Cpu8080Compatible* m_cpu8080;
    CpuZ80* m_z80;
};


// NMOS 6502
class Cpu6502DebugTarget : public CpuDebugTarget
{
public:
    Cpu6502DebugTarget(Cpu6502* cpu, int id);

    const char* getCpuName() override {return "6502";}

    int getRegCount() override;
    const DebugRegInfo& getRegInfo(int index) override;
    unsigned getReg(int index) override;
    void setReg(int index, unsigned value) override;

    uint16_t getPC() override;
    void setPC(uint16_t value) override;
    uint16_t getSP() override; // 0100h + S

    // the stack is bytes in page 1, S points to a free byte; JSR pushes the return address - 1
    uint16_t getStackTop() override {return uint16_t(getSP() + 1);}
    int getStackItemSize() override {return 1;}
    unsigned getStackEnd() override {return 0x200;}
    uint16_t getReturnAddr(uint16_t stackAddr) override {return uint16_t(CpuDebugTarget::getReturnAddr(stackAddr) + 1);}

    const char* getDisasmSyntaxName(int) override {return "6502";}
    void disassemble(uint16_t addr, DisasmInstr& instr, int syntax = 0) override;
    bool isReturn(uint16_t addr) override;

    // no I/O space: port breakpoints are not supported
    bool supportsBreakpoint(BreakpointType type) override {return getBreakpointClass(type) != BC_IO;}

private:
    Cpu6502* m_cpu6502;
};


#endif // DEBUGTARGET_H
