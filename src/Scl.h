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

// Scl.h
// Преобразование образов дисков TR-DOS из формата SCL в формат TRD,
// заголовочный файл

#ifndef SCL_H
#define SCL_H

#include <cstdint>

#include <vector>


// Размер заголовка образа SCL: сигнатура "SINCLAIR" и число файлов
const int SCL_HEADER_LEN = 9;


// Проверяет, является ли файл образом SCL
bool sclIsImage(const uint8_t* data, int len);

// Собирает образ TRD из образа SCL. Возвращает false, если образ поврежден
// или файлы не помещаются на диск
bool sclToTrd(const uint8_t* data, int len, std::vector<uint8_t>& trdImage);

#endif // SCL_H
