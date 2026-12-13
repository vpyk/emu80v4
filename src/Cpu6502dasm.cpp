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

#include <cstdio>

#include "Cpu6502dasm.h"

namespace {

enum AddrMode {
    AM_IMP, // implied
    AM_ACC, // accumulator: ASL A
    AM_IMM, // #$nn
    AM_ZP,  // $nn
    AM_ZPX, // $nn,X
    AM_ZPY, // $nn,Y
    AM_ABS, // $nnnn
    AM_ABX, // $nnnn,X
    AM_ABY, // $nnnn,Y
    AM_IND, // ($nnnn)
    AM_IZX, // ($nn,X)
    AM_IZY, // ($nn),Y
    AM_REL  // branch target
};

struct OpcodeInfo {
    const char* mnemonic;
    AddrMode mode;
    bool undocumented;
};

const OpcodeInfo c_opcodes[256] = {
    {"BRK", AM_IMP, false}, // 00
    {"ORA", AM_IZX, false}, // 01
    {"JAM", AM_IMP, true}, // 02
    {"SLO", AM_IZX, true}, // 03
    {"NOP", AM_ZP, true}, // 04
    {"ORA", AM_ZP, false}, // 05
    {"ASL", AM_ZP, false}, // 06
    {"SLO", AM_ZP, true}, // 07
    {"PHP", AM_IMP, false}, // 08
    {"ORA", AM_IMM, false}, // 09
    {"ASL", AM_ACC, false}, // 0A
    {"ANC", AM_IMM, true}, // 0B
    {"NOP", AM_ABS, true}, // 0C
    {"ORA", AM_ABS, false}, // 0D
    {"ASL", AM_ABS, false}, // 0E
    {"SLO", AM_ABS, true}, // 0F
    {"BPL", AM_REL, false}, // 10
    {"ORA", AM_IZY, false}, // 11
    {"JAM", AM_IMP, true}, // 12
    {"SLO", AM_IZY, true}, // 13
    {"NOP", AM_ZPX, true}, // 14
    {"ORA", AM_ZPX, false}, // 15
    {"ASL", AM_ZPX, false}, // 16
    {"SLO", AM_ZPX, true}, // 17
    {"CLC", AM_IMP, false}, // 18
    {"ORA", AM_ABY, false}, // 19
    {"NOP", AM_IMP, true}, // 1A
    {"SLO", AM_ABY, true}, // 1B
    {"NOP", AM_ABX, true}, // 1C
    {"ORA", AM_ABX, false}, // 1D
    {"ASL", AM_ABX, false}, // 1E
    {"SLO", AM_ABX, true}, // 1F
    {"JSR", AM_ABS, false}, // 20
    {"AND", AM_IZX, false}, // 21
    {"JAM", AM_IMP, true}, // 22
    {"RLA", AM_IZX, true}, // 23
    {"BIT", AM_ZP, false}, // 24
    {"AND", AM_ZP, false}, // 25
    {"ROL", AM_ZP, false}, // 26
    {"RLA", AM_ZP, true}, // 27
    {"PLP", AM_IMP, false}, // 28
    {"AND", AM_IMM, false}, // 29
    {"ROL", AM_ACC, false}, // 2A
    {"ANC", AM_IMM, true}, // 2B
    {"BIT", AM_ABS, false}, // 2C
    {"AND", AM_ABS, false}, // 2D
    {"ROL", AM_ABS, false}, // 2E
    {"RLA", AM_ABS, true}, // 2F
    {"BMI", AM_REL, false}, // 30
    {"AND", AM_IZY, false}, // 31
    {"JAM", AM_IMP, true}, // 32
    {"RLA", AM_IZY, true}, // 33
    {"NOP", AM_ZPX, true}, // 34
    {"AND", AM_ZPX, false}, // 35
    {"ROL", AM_ZPX, false}, // 36
    {"RLA", AM_ZPX, true}, // 37
    {"SEC", AM_IMP, false}, // 38
    {"AND", AM_ABY, false}, // 39
    {"NOP", AM_IMP, true}, // 3A
    {"RLA", AM_ABY, true}, // 3B
    {"NOP", AM_ABX, true}, // 3C
    {"AND", AM_ABX, false}, // 3D
    {"ROL", AM_ABX, false}, // 3E
    {"RLA", AM_ABX, true}, // 3F
    {"RTI", AM_IMP, false}, // 40
    {"EOR", AM_IZX, false}, // 41
    {"JAM", AM_IMP, true}, // 42
    {"SRE", AM_IZX, true}, // 43
    {"NOP", AM_ZP, true}, // 44
    {"EOR", AM_ZP, false}, // 45
    {"LSR", AM_ZP, false}, // 46
    {"SRE", AM_ZP, true}, // 47
    {"PHA", AM_IMP, false}, // 48
    {"EOR", AM_IMM, false}, // 49
    {"LSR", AM_ACC, false}, // 4A
    {"ALR", AM_IMM, true}, // 4B
    {"JMP", AM_ABS, false}, // 4C
    {"EOR", AM_ABS, false}, // 4D
    {"LSR", AM_ABS, false}, // 4E
    {"SRE", AM_ABS, true}, // 4F
    {"BVC", AM_REL, false}, // 50
    {"EOR", AM_IZY, false}, // 51
    {"JAM", AM_IMP, true}, // 52
    {"SRE", AM_IZY, true}, // 53
    {"NOP", AM_ZPX, true}, // 54
    {"EOR", AM_ZPX, false}, // 55
    {"LSR", AM_ZPX, false}, // 56
    {"SRE", AM_ZPX, true}, // 57
    {"CLI", AM_IMP, false}, // 58
    {"EOR", AM_ABY, false}, // 59
    {"NOP", AM_IMP, true}, // 5A
    {"SRE", AM_ABY, true}, // 5B
    {"NOP", AM_ABX, true}, // 5C
    {"EOR", AM_ABX, false}, // 5D
    {"LSR", AM_ABX, false}, // 5E
    {"SRE", AM_ABX, true}, // 5F
    {"RTS", AM_IMP, false}, // 60
    {"ADC", AM_IZX, false}, // 61
    {"JAM", AM_IMP, true}, // 62
    {"RRA", AM_IZX, true}, // 63
    {"NOP", AM_ZP, true}, // 64
    {"ADC", AM_ZP, false}, // 65
    {"ROR", AM_ZP, false}, // 66
    {"RRA", AM_ZP, true}, // 67
    {"PLA", AM_IMP, false}, // 68
    {"ADC", AM_IMM, false}, // 69
    {"ROR", AM_ACC, false}, // 6A
    {"ARR", AM_IMM, true}, // 6B
    {"JMP", AM_IND, false}, // 6C
    {"ADC", AM_ABS, false}, // 6D
    {"ROR", AM_ABS, false}, // 6E
    {"RRA", AM_ABS, true}, // 6F
    {"BVS", AM_REL, false}, // 70
    {"ADC", AM_IZY, false}, // 71
    {"JAM", AM_IMP, true}, // 72
    {"RRA", AM_IZY, true}, // 73
    {"NOP", AM_ZPX, true}, // 74
    {"ADC", AM_ZPX, false}, // 75
    {"ROR", AM_ZPX, false}, // 76
    {"RRA", AM_ZPX, true}, // 77
    {"SEI", AM_IMP, false}, // 78
    {"ADC", AM_ABY, false}, // 79
    {"NOP", AM_IMP, true}, // 7A
    {"RRA", AM_ABY, true}, // 7B
    {"NOP", AM_ABX, true}, // 7C
    {"ADC", AM_ABX, false}, // 7D
    {"ROR", AM_ABX, false}, // 7E
    {"RRA", AM_ABX, true}, // 7F
    {"NOP", AM_IMM, true}, // 80
    {"STA", AM_IZX, false}, // 81
    {"NOP", AM_IMM, true}, // 82
    {"SAX", AM_IZX, true}, // 83
    {"STY", AM_ZP, false}, // 84
    {"STA", AM_ZP, false}, // 85
    {"STX", AM_ZP, false}, // 86
    {"SAX", AM_ZP, true}, // 87
    {"DEY", AM_IMP, false}, // 88
    {"NOP", AM_IMM, true}, // 89
    {"TXA", AM_IMP, false}, // 8A
    {"ANE", AM_IMM, true}, // 8B
    {"STY", AM_ABS, false}, // 8C
    {"STA", AM_ABS, false}, // 8D
    {"STX", AM_ABS, false}, // 8E
    {"SAX", AM_ABS, true}, // 8F
    {"BCC", AM_REL, false}, // 90
    {"STA", AM_IZY, false}, // 91
    {"JAM", AM_IMP, true}, // 92
    {"SHA", AM_IZY, true}, // 93
    {"STY", AM_ZPX, false}, // 94
    {"STA", AM_ZPX, false}, // 95
    {"STX", AM_ZPY, false}, // 96
    {"SAX", AM_ZPY, true}, // 97
    {"TYA", AM_IMP, false}, // 98
    {"STA", AM_ABY, false}, // 99
    {"TXS", AM_IMP, false}, // 9A
    {"TAS", AM_ABY, true}, // 9B
    {"SHY", AM_ABX, true}, // 9C
    {"STA", AM_ABX, false}, // 9D
    {"SHX", AM_ABY, true}, // 9E
    {"SHA", AM_ABY, true}, // 9F
    {"LDY", AM_IMM, false}, // A0
    {"LDA", AM_IZX, false}, // A1
    {"LDX", AM_IMM, false}, // A2
    {"LAX", AM_IZX, true}, // A3
    {"LDY", AM_ZP, false}, // A4
    {"LDA", AM_ZP, false}, // A5
    {"LDX", AM_ZP, false}, // A6
    {"LAX", AM_ZP, true}, // A7
    {"TAY", AM_IMP, false}, // A8
    {"LDA", AM_IMM, false}, // A9
    {"TAX", AM_IMP, false}, // AA
    {"LXA", AM_IMM, true}, // AB
    {"LDY", AM_ABS, false}, // AC
    {"LDA", AM_ABS, false}, // AD
    {"LDX", AM_ABS, false}, // AE
    {"LAX", AM_ABS, true}, // AF
    {"BCS", AM_REL, false}, // B0
    {"LDA", AM_IZY, false}, // B1
    {"JAM", AM_IMP, true}, // B2
    {"LAX", AM_IZY, true}, // B3
    {"LDY", AM_ZPX, false}, // B4
    {"LDA", AM_ZPX, false}, // B5
    {"LDX", AM_ZPY, false}, // B6
    {"LAX", AM_ZPY, true}, // B7
    {"CLV", AM_IMP, false}, // B8
    {"LDA", AM_ABY, false}, // B9
    {"TSX", AM_IMP, false}, // BA
    {"LAS", AM_ABY, true}, // BB
    {"LDY", AM_ABX, false}, // BC
    {"LDA", AM_ABX, false}, // BD
    {"LDX", AM_ABY, false}, // BE
    {"LAX", AM_ABY, true}, // BF
    {"CPY", AM_IMM, false}, // C0
    {"CMP", AM_IZX, false}, // C1
    {"NOP", AM_IMM, true}, // C2
    {"DCP", AM_IZX, true}, // C3
    {"CPY", AM_ZP, false}, // C4
    {"CMP", AM_ZP, false}, // C5
    {"DEC", AM_ZP, false}, // C6
    {"DCP", AM_ZP, true}, // C7
    {"INY", AM_IMP, false}, // C8
    {"CMP", AM_IMM, false}, // C9
    {"DEX", AM_IMP, false}, // CA
    {"SBX", AM_IMM, true}, // CB
    {"CPY", AM_ABS, false}, // CC
    {"CMP", AM_ABS, false}, // CD
    {"DEC", AM_ABS, false}, // CE
    {"DCP", AM_ABS, true}, // CF
    {"BNE", AM_REL, false}, // D0
    {"CMP", AM_IZY, false}, // D1
    {"JAM", AM_IMP, true}, // D2
    {"DCP", AM_IZY, true}, // D3
    {"NOP", AM_ZPX, true}, // D4
    {"CMP", AM_ZPX, false}, // D5
    {"DEC", AM_ZPX, false}, // D6
    {"DCP", AM_ZPX, true}, // D7
    {"CLD", AM_IMP, false}, // D8
    {"CMP", AM_ABY, false}, // D9
    {"NOP", AM_IMP, true}, // DA
    {"DCP", AM_ABY, true}, // DB
    {"NOP", AM_ABX, true}, // DC
    {"CMP", AM_ABX, false}, // DD
    {"DEC", AM_ABX, false}, // DE
    {"DCP", AM_ABX, true}, // DF
    {"CPX", AM_IMM, false}, // E0
    {"SBC", AM_IZX, false}, // E1
    {"NOP", AM_IMM, true}, // E2
    {"ISC", AM_IZX, true}, // E3
    {"CPX", AM_ZP, false}, // E4
    {"SBC", AM_ZP, false}, // E5
    {"INC", AM_ZP, false}, // E6
    {"ISC", AM_ZP, true}, // E7
    {"INX", AM_IMP, false}, // E8
    {"SBC", AM_IMM, false}, // E9
    {"NOP", AM_IMP, false}, // EA
    {"SBC", AM_IMM, true}, // EB
    {"CPX", AM_ABS, false}, // EC
    {"SBC", AM_ABS, false}, // ED
    {"INC", AM_ABS, false}, // EE
    {"ISC", AM_ABS, true}, // EF
    {"BEQ", AM_REL, false}, // F0
    {"SBC", AM_IZY, false}, // F1
    {"JAM", AM_IMP, true}, // F2
    {"ISC", AM_IZY, true}, // F3
    {"NOP", AM_ZPX, true}, // F4
    {"SBC", AM_ZPX, false}, // F5
    {"INC", AM_ZPX, false}, // F6
    {"ISC", AM_ZPX, true}, // F7
    {"SED", AM_IMP, false}, // F8
    {"SBC", AM_ABY, false}, // F9
    {"NOP", AM_IMP, true}, // FA
    {"ISC", AM_ABY, true}, // FB
    {"NOP", AM_ABX, true}, // FC
    {"SBC", AM_ABX, false}, // FD
    {"INC", AM_ABX, false}, // FE
    {"ISC", AM_ABX, true}, // FF
};

const int c_modeLength[] = {1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 2, 2, 2};

} // namespace


std::string m6502Disassemble(uint16_t addr, const uint8_t* mem, int& length, bool& undocumented)
{
    const OpcodeInfo& info = c_opcodes[mem[0]];
    length = c_modeLength[info.mode];
    undocumented = info.undocumented;

    unsigned b = mem[1];
    unsigned w = mem[1] | (mem[2] << 8);
    char buf[32];

    switch (info.mode) {
    case AM_IMP:
        snprintf(buf, sizeof(buf), "%s", info.mnemonic);
        break;
    case AM_ACC:
        snprintf(buf, sizeof(buf), "%s A", info.mnemonic);
        break;
    case AM_IMM:
        snprintf(buf, sizeof(buf), "%s #$%02X", info.mnemonic, b);
        break;
    case AM_ZP:
        snprintf(buf, sizeof(buf), "%s $%02X", info.mnemonic, b);
        break;
    case AM_ZPX:
        snprintf(buf, sizeof(buf), "%s $%02X,X", info.mnemonic, b);
        break;
    case AM_ZPY:
        snprintf(buf, sizeof(buf), "%s $%02X,Y", info.mnemonic, b);
        break;
    case AM_ABS:
        snprintf(buf, sizeof(buf), "%s $%04X", info.mnemonic, w);
        break;
    case AM_ABX:
        snprintf(buf, sizeof(buf), "%s $%04X,X", info.mnemonic, w);
        break;
    case AM_ABY:
        snprintf(buf, sizeof(buf), "%s $%04X,Y", info.mnemonic, w);
        break;
    case AM_IND:
        snprintf(buf, sizeof(buf), "%s ($%04X)", info.mnemonic, w);
        break;
    case AM_IZX:
        snprintf(buf, sizeof(buf), "%s ($%02X,X)", info.mnemonic, b);
        break;
    case AM_IZY:
        snprintf(buf, sizeof(buf), "%s ($%02X),Y", info.mnemonic, b);
        break;
    case AM_REL:
        snprintf(buf, sizeof(buf), "%s $%04X", info.mnemonic, unsigned(uint16_t(addr + 2 + int8_t(b))));
        break;
    }

    return buf;
}
