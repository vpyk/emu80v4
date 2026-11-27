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

// Scl.cpp
// Преобразование образов дисков TR-DOS из формата SCL в формат TRD

#include <cstring>

#include "Scl.h"

using namespace std;


// Образ SCL: сигнатура "SINCLAIR", число файлов, таблица 14-байтных описателей
// (это первые 14 байт записи каталога TRD, т.е. без стартовых сектора и дорожки),
// данные файлов, каждый из которых занимает целое число секторов, и 4-байтная
// контрольная сумма в конце файла
namespace {

const int SCL_SIGNATURE_LEN = 8;
const int SCL_ENTRY_LEN = 14;

const int TRD_SECTOR_SIZE = 256;
const int TRD_SECTORS_PER_TRACK = 16;
const int TRD_SECTORS = 2560; // 80 дорожек * 2 стороны * 16 секторов
const int TRD_IMAGE_SIZE = TRD_SECTORS * TRD_SECTOR_SIZE;
const int TRD_ENTRY_LEN = 16;
const int TRD_CATALOG_ENTRIES = 128;
const int TRD_INFO_SECTOR = 0x800; // трек 0, сектор 9
// Нулевая сторона нулевого трека занята каталогом и информационным сектором
const int TRD_FIRST_DATA_SECTOR = 16;

} // namespace


bool sclIsImage(const uint8_t* data, int len)
{
    return data && len >= SCL_HEADER_LEN && !memcmp(data, "SINCLAIR", SCL_SIGNATURE_LEN);
}


bool sclToTrd(const uint8_t* data, int len, vector<uint8_t>& trdImage)
{
    if (!sclIsImage(data, len))
        return false;

    trdImage.clear();

    int fileCount = data[SCL_HEADER_LEN - 1];
    if (fileCount < 1 || fileCount > TRD_CATALOG_ENTRIES)
        return false;

    // Контрольная сумма (4 байта) в конце образа не проверяется и может отсутствовать
    int dataPos = SCL_HEADER_LEN + fileCount * SCL_ENTRY_LEN;
    if (dataPos > len)
        return false;

    trdImage.assign(TRD_IMAGE_SIZE, 0);

    int curSector = TRD_FIRST_DATA_SECTOR;

    for (int i = 0; i < fileCount; i++) {
        const uint8_t* entry = data + SCL_HEADER_LEN + i * SCL_ENTRY_LEN;
        int fileLen = entry[9] | (entry[10] << 8);

        // Место, занимаемое файлом в образе SCL, может быть больше его длины
        int entrySectors = entry[13];
        if (entrySectors == 0)
            entrySectors = (fileLen + TRD_SECTOR_SIZE - 1) / TRD_SECTOR_SIZE;
        int blockLen = entrySectors * TRD_SECTOR_SIZE;
        if (fileLen > blockLen)
            fileLen = blockLen;

        if (dataPos + blockLen > len) {
            trdImage.clear();
            return false;
        }

        int sectors = (fileLen + TRD_SECTOR_SIZE - 1) / TRD_SECTOR_SIZE;
        if (curSector + sectors > TRD_SECTORS) {
            trdImage.clear();
            return false; // файлы не помещаются на диск
        }

        uint8_t* trdEntry = &trdImage[i * TRD_ENTRY_LEN];
        memcpy(trdEntry, entry, 9); // имя и тип файла
        trdEntry[9] = entry[11]; // адрес загрузки
        trdEntry[10] = entry[12];
        trdEntry[11] = uint8_t(fileLen); // длина файла
        trdEntry[12] = uint8_t(fileLen >> 8);
        trdEntry[13] = uint8_t(sectors); // размер файла в секторах
        trdEntry[14] = uint8_t(curSector % TRD_SECTORS_PER_TRACK); // стартовый сектор
        trdEntry[15] = uint8_t(curSector / TRD_SECTORS_PER_TRACK); // стартовая дорожка

        memcpy(&trdImage[curSector * TRD_SECTOR_SIZE], data + dataPos, fileLen);

        dataPos += blockLen;
        curSector += sectors;
    }

    int freeSectors = TRD_SECTORS - curSector;

    uint8_t* info = &trdImage[TRD_INFO_SECTOR];
    info[0xE1] = uint8_t(curSector % TRD_SECTORS_PER_TRACK); // первый свободный сектор
    info[0xE2] = uint8_t(curSector / TRD_SECTORS_PER_TRACK); // первая свободная дорожка
    info[0xE3] = 0x16; // тип диска: 80 дорожек, 2 стороны
    info[0xE4] = uint8_t(fileCount); // число файлов
    info[0xE5] = uint8_t(freeSectors); // число свободных секторов
    info[0xE6] = uint8_t(freeSectors >> 8);
    info[0xE7] = 0x10;
    memset(info + 0xF5, ' ', 8); // метка диска

    return true;
}
