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

#ifndef DISKIMAGE_H
#define DISKIMAGE_H

#include "PalFile.h"

#include "EmuObjects.h"


const int DISKIMAGE_NOTIFY_FILEOPENED = 1;
const int DISKIMAGE_NOTIFY_FILECLOSED = 2;


// Режим записи образа диска
enum DiskWriteMode {
    DWM_READ_WRITE, // запись в файл образа
    DWM_READ_ONLY, // запись запрещена
    DWM_SESSION // запись в память, в файле образа изменения не сохраняются
};


// Носитель образа диска: доступ к данным образа
class ImageStorage
{
public:
    virtual ~ImageStorage() {}

    virtual bool isOpen() const = 0;
    virtual bool isFileBacked() const = 0;
    virtual void close() = 0;
    virtual int64_t getSize() const = 0;
    virtual int getPos() const = 0;
    virtual void seek(int pos) = 0;
    virtual uint8_t read8() = 0;
    virtual void write8(uint8_t value) = 0;
};


// Образ в файле, чтение и запись идут в файл
class FileStorage : public ImageStorage
{
public:
    bool open(const std::string& fileName, const std::string& mode);

    bool isOpen() const override {return m_file.isOpen();}
    bool isFileBacked() const override {return true;}
    void close() override {m_file.close();}
    int64_t getSize() const override {return m_file.getSize();}
    int getPos() const override {return int(m_file.getPos());}
    void seek(int pos) override {m_file.seek(pos);}
    uint8_t read8() override {return m_file.read8();}
    void write8(uint8_t value) override {m_file.write8(value);}

private:
    PalFile m_file;
};


// Образ в файле, изменения пишутся в память и при закрытии отбрасываются
class CowStorage : public ImageStorage
{
public:
    bool open(const std::string& fileName);

    bool isOpen() const override {return m_file.isOpen();}
    bool isFileBacked() const override {return true;}
    void close() override;
    int64_t getSize() const override {return m_size;}
    int getPos() const override {return m_pos;}
    void seek(int pos) override {m_pos = pos;}
    uint8_t read8() override;
    void write8(uint8_t value) override;

private:
    enum { BLOCK_SIZE = 4096 };

    // Возвращает блок, при первом обращении заполняя его содержимым файла
    std::vector<uint8_t>& touchedBlock(int blockNum);

    PalFile m_file;
    std::map<int, std::vector<uint8_t> > m_blocks;
    int64_t m_size = 0;
    int m_pos = 0;
    int64_t m_filePos = -1; // позиция файла, -1 если она не соответствует m_pos
};


// Образ в памяти, файла-основы нет
class RamStorage : public ImageStorage
{
public:
    void assign(std::vector<uint8_t>& data) {m_data.swap(data); m_pos = 0;}

    bool isOpen() const override {return !m_data.empty();}
    bool isFileBacked() const override {return false;}
    void close() override {m_data.clear(); m_pos = 0;}
    int64_t getSize() const override {return int64_t(m_data.size());}
    int getPos() const override {return m_pos;}
    void seek(int pos) override {m_pos = pos;}
    uint8_t read8() override;
    void write8(uint8_t value) override;

private:
    std::vector<uint8_t> m_data;
    int m_pos = 0;
};


class DiskImage : public EmuObject
{
public:
    DiskImage();
    virtual ~DiskImage();

    bool setProperty(const std::string& propertyName, const EmuValuesList& values) override;
    std::string getPropertyStringValue(const std::string& propertyName) override;

    bool assignFileName(std::string fileName);
    void chooseFile();
    void close();
    int64_t getSize();
    void setWriteMode(DiskWriteMode mode);
    inline void setLabel(std::string label) {m_label = label;}
    inline std::string getLabel() {return m_label;}

    DiskWriteMode getWriteMode() {return m_writeMode;}
    bool getWriteProtectStatus();
    bool getImagePresent() {return isOpen();}

    void setCurOffset(int offset);
    bool read(uint8_t* buf, int len);
    bool write(uint8_t* buf, int len);
    uint8_t read8();

    void setOwner(EmuObject* owner) {m_owner = owner;}

    static EmuObject* create(const EmuValuesList&) {return new DiskImage();}

protected:
    // Открывает образ в текущем режиме записи, возвращает false при неудаче
    virtual bool openStorage(const std::string& fileName);
    void closeStorage();
    bool isOpen() const {return m_storage && m_storage->isOpen();}

    DiskWriteMode m_writeMode = DWM_READ_WRITE;
    // writeMode задан явно, устаревшее свойство readOnly больше не применяется
    bool m_writeModeDefined = false;
    std::string m_fileName;
    std::string m_permanentFileName;
    bool m_autoMount = false;
    std::string m_filter;
    ImageStorage* m_storage = nullptr;
    std::string m_label;

private:
    EmuObject* m_owner = nullptr;
};


class FdImage : public DiskImage
{
    public:
        FdImage(int nTracks, int nHeads, int nSectors, int sectorSize);

        void reset() override;
        //bool setProperty(const std::string& propertyName, const EmuValuesList& values) override;
        //std::string getPropertyStringValue(const std::string& propertyName) override;

        void setCurTrack(int track);
        void setCurHead(int head);
        void startSectorAccess(int sector);

        int readSectorAddress();
        bool getReadyStatus();

        uint8_t readNextByte();
        uint8_t readByte(int offset);

        void writeNextByte(uint8_t bt);
        void writeByte(int offset, uint8_t bt);

        int getSectors() {return m_nSectors;}
        int getSectorSize() {return m_sectorSize;}

        static EmuObject* create(const EmuValuesList& parameters) {return new FdImage(parameters[0].asInt(), parameters[1].asInt(), parameters[2].asInt(), parameters[3].asInt());} // add check!

    protected:
        bool openStorage(const std::string& fileName) override;

    private:
        int m_nTracks;
        int m_nHeads;
        int m_nSectors;
        int m_sectorSize;

        int m_curTrack;
        int m_curHead;
        int m_curSector;
        int m_curSectorOffset;

        void seek(int offset);
};

#endif // DISKIMAGE_H
