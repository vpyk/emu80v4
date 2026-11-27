/*
 *  Emu80 v. 4.x
 *  © Viktor Pykhonin <pyk@mail.ru>, 2017-2026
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

#include "Pal.h"
#include "Globals.h"
#include "DiskImage.h"
#include "Emulation.h"
#include "Platform.h"
#include "EmuWindow.h"
#include "Scl.h"

using namespace std;


//////// Носители образа диска

bool FileStorage::open(const string& fileName, const string& mode)
{
    return m_file.open(fileName.c_str(), mode);
}


bool CowStorage::open(const string& fileName)
{
    close();

    if (!m_file.open(fileName.c_str(), "r"))
        return false;

    m_size = m_file.getSize();
    return true;
}


void CowStorage::close()
{
    m_file.close();
    m_blocks.clear();
    m_size = 0;
    m_pos = 0;
    m_filePos = -1;
}


uint8_t CowStorage::read8()
{
    int pos = m_pos++;
    if (!m_file.isOpen() || pos < 0 || pos >= m_size)
        return 0;

    auto block = m_blocks.find(pos / BLOCK_SIZE);
    if (block != m_blocks.end())
        return block->second[pos % BLOCK_SIZE];

    if (m_filePos != pos) {
        m_file.seek(pos);
        m_filePos = pos;
    }
    uint8_t value = m_file.read8();
    m_filePos = pos + 1;

    return value;
}


void CowStorage::write8(uint8_t value)
{
    int pos = m_pos++;
    if (!m_file.isOpen() || pos < 0)
        return;

    // Как и запись в обычный файл, запись за концом образа расширяет его.
    // Новые области остаются в памяти и при закрытии отбрасываются.
    if (pos >= m_size)
        m_size = int64_t(pos) + 1;

    touchedBlock(pos / BLOCK_SIZE)[pos % BLOCK_SIZE] = value;
}


vector<uint8_t>& CowStorage::touchedBlock(int blockNum)
{
    vector<uint8_t>& block = m_blocks[blockNum];

    if (block.empty()) {
        block.resize(BLOCK_SIZE, 0);
        int base = blockNum * BLOCK_SIZE;
        m_file.seek(base);
        for (int i = 0; i < BLOCK_SIZE && base + i < m_size; i++)
            block[i] = m_file.read8();
        m_filePos = -1; // позиция файла больше не соответствует m_pos
    }

    return block;
}


uint8_t RamStorage::read8()
{
    int pos = m_pos++;
    return pos >= 0 && pos < int(m_data.size()) ? m_data[pos] : 0;
}


void RamStorage::write8(uint8_t value)
{
    int pos = m_pos++;
    if (pos >= 0 && pos < int(m_data.size()))
        m_data[pos] = value;
}


// Читает образ SCL и собирает из него образ TRD
static bool readSclImage(const string& fileName, vector<uint8_t>& trdImage)
{
    const int64_t MAX_SCL_SIZE = 8 * 1024 * 1024;

    PalFile file;
    if (!file.open(fileName.c_str(), "r"))
        return false;

    int64_t size = file.getSize();
    if (size < SCL_HEADER_LEN || size > MAX_SCL_SIZE)
        return false;

    // Сначала проверяем сигнатуру, чтобы не читать целиком образы других форматов
    uint8_t header[SCL_HEADER_LEN];
    file.seek(0);
    for (int i = 0; i < SCL_HEADER_LEN; i++)
        header[i] = file.read8();

    if (!sclIsImage(header, SCL_HEADER_LEN))
        return false;

    vector<uint8_t> data;
    data.resize(size_t(size));
    memcpy(&data[0], header, SCL_HEADER_LEN);
    for (int64_t i = SCL_HEADER_LEN; i < size; i++)
        data[size_t(i)] = file.read8();

    return sclToTrd(&data[0], int(size), trdImage);
}


//////// Образ диска

DiskImage::DiskImage()
{
    //
}


DiskImage::~DiskImage()
{
    closeStorage();
}


void DiskImage::closeStorage()
{
    delete m_storage;
    m_storage = nullptr;
}


bool DiskImage::openStorage(const string& fileName)
{
    closeStorage();

    if (m_writeMode == DWM_SESSION) {
        CowStorage* storage = new CowStorage();
        if (storage->open(fileName)) {
            m_storage = storage;
            return true;
        }
        delete storage;
        return false;
    }

    FileStorage* storage = new FileStorage();
    if (storage->open(fileName, m_writeMode == DWM_READ_ONLY ? "r" : "r+")) {
        m_storage = storage;
        return true;
    }

    delete storage;
    return false;
}


bool DiskImage::assignFileName(string fileName)
{
    if (isOpen() && fileName == m_fileName)
        return true;

    closeStorage();
    m_fileName.clear();

    if (!fileName.empty()) {
        m_fileName = palMakeFullFileName(fileName);
        if (!openStorage(m_fileName))
            m_fileName.clear();
    }

    reset();

    if (m_owner) {
        if (isOpen())
            m_owner->notify(this, DISKIMAGE_NOTIFY_FILEOPENED);
        else
            m_owner->notify(this, DISKIMAGE_NOTIFY_FILECLOSED);
    }

    return isOpen();
}


void DiskImage::chooseFile()
{
    string fileName = palOpenFileDialog("Open floppy disk image file", m_filter, false, m_platform->getWindow());
    g_emulation->restoreFocus();
    if (fileName != "")
        assignFileName(fileName);
}


void DiskImage::close()
{
    if (isOpen())
        m_storage->close();
}


int64_t DiskImage::getSize()
{
    return m_storage ? m_storage->getSize() : 0;
}


void DiskImage::setWriteMode(DiskWriteMode mode)
{
    if (isOpen() && !m_storage->isFileBacked()) {
        m_writeMode = DWM_SESSION;
        return;
    }

    if (m_writeMode == mode)
        return;

    m_writeMode = mode;

    // Образ переоткрывается в новом режиме, несохраненные изменения отбрасываются
    if (isOpen() && m_storage->isFileBacked()) {
        string fileName = m_fileName;
        int pos = m_storage->getPos();
        closeStorage();
        if (assignFileName(fileName) && m_storage)
            m_storage->seek(pos);
    }
}


bool DiskImage::getWriteProtectStatus()
{
    return m_writeMode == DWM_READ_ONLY;
}


void DiskImage::setCurOffset(int offset)
{
    if (m_storage)
        m_storage->seek(offset);
}


bool DiskImage::read(uint8_t* buf, int len)
{
    if (!isOpen())
        return false;
    for (int i = 0; i < len; i++)
        buf[i] = m_storage->read8();
    return true;
}


bool DiskImage::write(uint8_t* buf, int len)
{
    if (!isOpen() || m_writeMode == DWM_READ_ONLY)
        return false;
    for (int i = 0; i < len; i++)
        m_storage->write8(buf[i]);
    return true;
}


uint8_t DiskImage::read8()
{
    if (!isOpen())
        return 0;
    return m_storage->read8();
}


bool DiskImage::setProperty(const string& propertyName, const EmuValuesList& values)
{
    if (EmuObject::setProperty(propertyName, values))
        return true;

    if (propertyName == "fileName") {
        bool res = assignFileName(values[0].asString());
        if (m_autoMount)
            m_permanentFileName = m_fileName;
        return res;
    } else if (propertyName == "permanentFileName") {
        m_permanentFileName = values[0].asString();
        return m_permanentFileName.empty() ? true : assignFileName(m_permanentFileName);
    } else if (propertyName == "filter") {
        m_filter = values[0].asString();
        return true;
    } else if (propertyName == "label") {
        m_label = values[0].asString();
        return true;
    } else if (propertyName == "writeMode") {
        DiskWriteMode mode;
        if (values[0].asString() == "rw")
            mode = DWM_READ_WRITE;
        else if (values[0].asString() == "ro")
            mode = DWM_READ_ONLY;
        else if (values[0].asString() == "session")
            mode = DWM_SESSION;
        else
            return false;
        m_writeModeDefined = true;
        setWriteMode(mode);
        return true;
    } else if (propertyName == "readOnly") {
        // Устаревшее свойство, не применяется, если writeMode уже задан
        if (m_writeModeDefined)
            return true;
        if (values[0].asString() == "yes")
            setWriteMode(DWM_READ_ONLY);
        else if (values[0].asString() == "no")
            setWriteMode(DWM_READ_WRITE);
        else
            return false;
        return true;
    } else if (propertyName == "autoMount") {
        if (values[0].asString() == "yes") {
            m_autoMount = true;
            m_permanentFileName = m_fileName;
        } else if (values[0].asString() == "no") {
            m_autoMount = false;
            m_permanentFileName = "";
        }
        return true;
    }
    return false;
}


string DiskImage::getPropertyStringValue(const string& propertyName)
{
    string res;

    res = EmuObject::getPropertyStringValue(propertyName);
    if (res != "")
        return res;

    if (propertyName == "label")
        return m_label;
    else if (propertyName == "fileName" && isOpen())
        return m_fileName;
    else if (propertyName == "permanentFileName")
        return m_permanentFileName;
    else if (propertyName == "writeMode")
        return m_writeMode == DWM_READ_ONLY ? "ro" : (m_writeMode == DWM_SESSION ? "session" : "rw");
    else if (propertyName == "readOnly")
        return getWriteProtectStatus() ? "yes" : "no";
    else if (propertyName == "autoMount")
        return m_autoMount ? "yes" : "no";

    return "";
}


FdImage::FdImage(int nTracks, int nHeads, int nSectors, int sectorSize)
{
    m_nTracks = nTracks;
    m_nHeads = nHeads;
    m_nSectors = nSectors;
    m_sectorSize = sectorSize;

    m_curTrack = 0;
    m_curHead = 0;
    m_curSector = 0;
    m_curSectorOffset = m_sectorSize; // >= sectorSize
}


bool FdImage::openStorage(const string& fileName)
{
    // Образы SCL преобразуются в TRD, поддерживается только геометрия TR-DOS
    if (m_nTracks == 80 && m_nHeads == 2 && m_nSectors == 16 && m_sectorSize == 256) {
        vector<uint8_t> trdImage;
        if (readSclImage(fileName, trdImage)) {
            closeStorage();
            RamStorage* storage = new RamStorage();
            storage->assign(trdImage);
            m_storage = storage;
            // SCL преобразуется в оперативный TRD-образ и не сохраняется обратно
            // в исходный файл.
            m_writeMode = DWM_SESSION;
            return true;
        }
    }

    return DiskImage::openStorage(fileName);
}


void FdImage::reset()
{
    m_curTrack = 0;
    m_curHead = 0;
    m_curSector = 0;
    m_curSectorOffset = m_sectorSize; // >= sectorSize
}


uint8_t FdImage::readNextByte()
{
    if (!isOpen())
        return 0;
    if (m_curSectorOffset == 0)
        seek(0);
    ++m_curSectorOffset;
    return m_storage->read8();
}


uint8_t FdImage::readByte(int offset)
{
    if (!isOpen())
        return 0;
    seek(offset);
    return m_storage->read8();
}

void FdImage::writeNextByte(uint8_t bt)
{
    if (!isOpen() || m_writeMode == DWM_READ_ONLY)
        return;
    if (m_curSectorOffset == 0)
        seek(0);
    m_storage->write8(bt);
    ++m_curSectorOffset;
}


void FdImage::writeByte(int offset, uint8_t bt)
{
    if (!isOpen() || m_writeMode == DWM_READ_ONLY)
        return;
    seek(offset);
    m_storage->write8(bt);
}


bool FdImage::getReadyStatus()
{
    return isOpen() && (m_curSectorOffset < m_sectorSize);
}


void FdImage::setCurTrack(int track)
{
    m_curTrack = track;
}


void FdImage::setCurHead(int head)
{
    m_curHead = head;
}


void FdImage::startSectorAccess(int sector)
{
    m_curSector = sector;
    m_curSectorOffset = 0;
}


int FdImage::readSectorAddress()
{
    m_curSector = (m_curSector + 1) % m_nSectors;
    return m_curSector;
}


void FdImage::seek(int offset = 0)
{
    int ofs = offset + (m_curSector + (m_curHead + m_curTrack * m_nHeads) * m_nSectors) * m_sectorSize;
    if (m_storage)
        m_storage->seek(ofs);
    m_curSectorOffset = offset;
}
