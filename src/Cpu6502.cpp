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

// Emu80 wrapper for the m6502 core from the chips project by Andre Weissflog.

#include "Globals.h"

#define CHIPS_IMPL
#include "Cpu6502.h"

#include "CpuHook.h"
#include "CpuWaits.h"
#include "Emulation.h"

using namespace std;


Cpu6502::Cpu6502()
{
    REG_INPUT("irq", Cpu6502::setIrq);
    REG_INPUT("nmi", Cpu6502::setNmi);
    REG_INPUT("rdy", Cpu6502::setRdy);

    reset();
}


void Cpu6502::reset()
{
    m6502_desc_t desc = {};
    m_pins = m6502_init(&m_cpu, &desc);
    m_curCycleTState = 0;
    m_instructionStarted = false;
}


void Cpu6502::setIrq(uint32_t value)
{
    if (value)
        m_pins |= M6502_IRQ;
    else
        m_pins &= ~M6502_IRQ;
}


void Cpu6502::setNmi(uint32_t value)
{
    if (value)
        m_pins |= M6502_NMI;
    else
        m_pins &= ~M6502_NMI;
}


void Cpu6502::setRdy(uint32_t value)
{
    if (value)
        m_pins |= M6502_RDY;
    else
        m_pins &= ~M6502_RDY;
}


void Cpu6502::busCycle()
{
    uint16_t addr = M6502_GET_ADDR(m_pins);

    if (m_contention)
        m_curClock += m_kDiv * m_contention->getMemContention(addr, getCurMCycleClock());

    if (m_pins & M6502_RW) {
        M6502_SET_DATA(m_pins, as_input(addr));
    } else
        as_output(addr, M6502_GET_DATA(m_pins));
}


void Cpu6502::operate()
{
    if (!m_instructionStarted && !(m_pins & M6502_RES) && !m_hooksDisabled) {
        list<CpuHook*>* hookList = m_hookArray[getPC()];
        if (hookList && processHooks(hookList))
            return;
    }

    int cycles = 0;
    bool rdyStall;
    m_instructionStarted = true;
    m_curCycleTState = 0;

    for (;;) {
        rdyStall = (m_pins & (M6502_RW | M6502_RDY)) == (M6502_RW | M6502_RDY);

        m_pins = m6502_tick(&m_cpu, m_pins);
        busCycle();

        ++cycles;
        ++m_curCycleTState;

        if (rdyStall || (m_pins & M6502_SYNC))
            break;
    }

    m_curClock += m_kDiv * cycles;

    if (!rdyStall && (m_pins & M6502_SYNC)) {
        m_instructionStarted = false;
        m_curCycleTState = 0;
    }

    endContention();

    if (m_stepReq && !m_instructionStarted)
        onDebugStep();
}


void Cpu6502::setPC(uint16_t value)
{
    m6502_set_pc(&m_cpu, value);

    if (m_pins & M6502_SYNC) {
        M6502_SET_ADDR(m_pins, value);
        if (m_addrSpace)
            M6502_SET_DATA(m_pins, m_addrSpace->readByte(value));
    }
}


void Cpu6502::hrq(int ticks)
{
    m_curClock += ticks;
}
