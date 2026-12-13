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

#ifndef CPU6502_H
#define CPU6502_H

#include "Cpu.h"
#include "chips/m6502.h"


class Cpu6502 : public Cpu
{
    public:
        Cpu6502();

        CpuType getType() override {return Cpu::CPU_6502;}

        void reset() override;
        void operate() override;
        void interrupt(int value) override {setIrq(value);}

        int getCurMCycleTState() override {return m_instructionStarted ? m_curCycleTState : 0;}

        uint8_t getA() {return m6502_a(&m_cpu);}
        uint8_t getX() {return m6502_x(&m_cpu);}
        uint8_t getY() {return m6502_y(&m_cpu);}
        uint8_t getS() {return m6502_s(&m_cpu);}
        uint8_t getP() {return m6502_p(&m_cpu);}
        uint16_t getPC() {return m6502_pc(&m_cpu);}

        void setA(uint8_t value) {m6502_set_a(&m_cpu, value);}
        void setX(uint8_t value) {m6502_set_x(&m_cpu, value);}
        void setY(uint8_t value) {m6502_set_y(&m_cpu, value);}
        void setS(uint8_t value) {m6502_set_s(&m_cpu, value);}
        void setP(uint8_t value) {m6502_set_p(&m_cpu, value);}
        void setPC(uint16_t value);

        void hrq(int ticks) override;

        static EmuObject* create(const EmuValuesList&) {return new Cpu6502();}

    private:
        m6502_t m_cpu;
        uint64_t m_pins = 0;
        int m_curCycleTState = 0;
        bool m_instructionStarted = false;

        void setIrq(uint32_t value);
        void setNmi(uint32_t value);
        void setRdy(uint32_t value);
        void busCycle();
};

#endif // CPU6502_H
