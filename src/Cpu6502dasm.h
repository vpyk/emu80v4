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

#ifndef CPU6502DASM_H
#define CPU6502DASM_H

#include <cstdint>
#include <string>

// NMOS 6502 disassembler. mem holds 3 bytes at addr. Undocumented opcodes are shown
// with their common names (SLO, LAX, DCP, JAM...) and reported by 'undocumented'.
std::string m6502Disassemble(uint16_t addr, const uint8_t* mem, int& length, bool& undocumented);

#endif // CPU6502DASM_H
