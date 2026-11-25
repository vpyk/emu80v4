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

#include "Globals.h"
#include "AddrSpace.h"
#include "Emulation.h"

using namespace std;

AddrSpace::AddrSpace(uint8_t nullByte)
{
    m_nullByte = nullByte;
    m_itemCountR = m_itemCountW = 0;
    /*m_firstAddressesR = new int [m_maxAsItems];
    m_firstAddressesW = new int [m_maxAsItems];
    m_itemSizesR = new int [m_maxAsItems];
    m_itemSizesW = new int [m_maxAsItems];
    m_devFirstAddressesR = new int [m_maxAsItems];
    m_devFirstAddressesW = new int [m_maxAsItems];
    m_addrDevicesR = new AddressableDevice* [m_maxAsItems];
    m_addrDevicesW = new AddressableDevice* [m_maxAsItems];*/
}


void AddrSpace::addRange(int firstAddr, int lastAddr, AddressableDevice* addrDevice, int devFirstAddr)
{
    addReadRange(firstAddr, lastAddr, addrDevice, devFirstAddr);
    addWriteRange(firstAddr, lastAddr, addrDevice, devFirstAddr);
}


void AddrSpace::addReadRange(int firstAddr, int lastAddr, AddressableDevice* addrDevice, int devFirstAddr)
{
    auto devIt = m_devicesRVector.begin();
    auto firstIt = m_firstAddressesRVector.begin();
    auto sizeIt = m_itemSizesRVector.begin();
    auto devFirstIt = m_devFirstAddressesRVector.begin();
    for (int i = 0; i < m_itemCountR && m_firstAddressesR[i] <= firstAddr; i++, devIt++, firstIt++, sizeIt++, devFirstIt++);

    m_devicesRVector.insert(devIt, addrDevice);
    m_firstAddressesRVector.insert(firstIt, firstAddr);
    m_itemSizesRVector.insert(sizeIt, lastAddr - firstAddr + 1);
    m_devFirstAddressesRVector.insert(devFirstIt, devFirstAddr);

    m_itemCountR++;

    m_devicesRVector.resize(m_itemCountR);
    m_firstAddressesRVector.resize(m_itemCountR);
    m_itemSizesRVector.resize(m_itemCountR);
    m_devFirstAddressesRVector.resize(m_itemCountR);

    m_devicesR = m_devicesRVector.data();
    m_firstAddressesR = m_firstAddressesRVector.data();
    m_itemSizesR = m_itemSizesRVector.data();
    m_devFirstAddressesR = m_devFirstAddressesRVector.data();
}


void AddrSpace::addWriteRange(int firstAddr, int lastAddr, AddressableDevice* addrDevice, int devFirstAddr)
{
    auto devIt = m_devicesWVector.begin();
    auto firstIt = m_firstAddressesWVector.begin();
    auto sizeIt = m_itemSizesWVector.begin();
    auto devFirstIt = m_devFirstAddressesWVector.begin();
    for (int i = 0; i < m_itemCountW && m_firstAddressesW[i] <= firstAddr; i++, devIt++, firstIt++, sizeIt++, devFirstIt++);

    m_devicesWVector.insert(devIt, addrDevice);
    m_firstAddressesWVector.insert(firstIt, firstAddr);
    m_itemSizesWVector.insert(sizeIt, lastAddr - firstAddr + 1);
    m_devFirstAddressesWVector.insert(devFirstIt, devFirstAddr);

    m_itemCountW++;

    m_devicesWVector.resize(m_itemCountW);
    m_firstAddressesWVector.resize(m_itemCountW);
    m_itemSizesWVector.resize(m_itemCountW);
    m_devFirstAddressesWVector.resize(m_itemCountW);

    m_devicesW = m_devicesWVector.data();
    m_firstAddressesW = m_firstAddressesWVector.data();
    m_itemSizesW = m_itemSizesWVector.data();
    m_devFirstAddressesW = m_devFirstAddressesWVector.data();
}


uint8_t AddrSpace::readByte(int addr)
{
    if (m_addrMask)
        addr &= m_addrMask;
    int i;
    for (i = 0; i < m_itemCountR && m_firstAddressesR[i] <= addr; i++);
    if (i == 0)
        return m_nullByte;
    i--;
    return addr - m_firstAddressesR[i] < m_itemSizesR[i] ? m_devicesR[i]->readByte(addr - m_firstAddressesR[i] + m_devFirstAddressesR[i]) : m_nullByte;
}


void AddrSpace::writeByte(int addr, uint8_t value)
{
    if (m_addrMask)
        addr &= m_addrMask;
    int i;
    for (i = 0; i < m_itemCountW && m_firstAddressesW[i] <= addr; i++);
    if (i == 0)
        return;
    i--;
    if (addr - m_firstAddressesW[i] < m_itemSizesW[i])
        m_devicesW[i]->writeByte(addr - m_firstAddressesW[i] + m_devFirstAddressesW[i], value);
}


bool AddrSpace::setProperty(const string& propertyName, const EmuValuesList& values)
{
    if (AddressableDevice::setProperty(propertyName, values))
        return true;

    if (propertyName == "range" && values[1].isInt() && values[2].isInt()) {
        addRange(values[1].asInt(), values[2].asInt(), static_cast<AddressableDevice*>(g_emulation->findObject(values[0].asString())), values[3].asInt());
        return true;
    } else if (propertyName == "readRange" && values[1].isInt() && values[2].isInt()) {
        addReadRange(values[1].asInt(), values[2].asInt(), static_cast<AddressableDevice*>(g_emulation->findObject(values[0].asString())), values[3].asInt());
        return true;
    } else if (propertyName == "writeRange" && values[1].isInt() && values[2].isInt()) {
        addWriteRange(values[1].asInt(), values[2].asInt(), static_cast<AddressableDevice*>(g_emulation->findObject(values[0].asString())), values[3].asInt());
        return true;
    }

    return false;
}



AddrSpaceMapper::AddrSpaceMapper(int nPages)
{
    m_nPages = nPages;
    m_pages = new AddressableDevice* [nPages];
    m_offsets = new int[nPages];
    for (int i = 0; i < nPages; i++) {
        m_pages[i] = nullptr;
        m_offsets[i] = 0;
    }
}


AddrSpaceMapper::~AddrSpaceMapper()
{
    delete[] m_pages;
    delete[] m_offsets;
}


void AddrSpaceMapper::attachPage(int page, AddressableDevice* as, int offset = 0)
{
    if (page < m_nPages) {
        m_pages[page] = as;
        m_offsets[page] = offset;
    }
}


void AddrSpaceMapper::setCurPage(int page)
{
    if (page < m_nPages)
        m_curPage = page;
}


void AddrSpaceMapper::reset()
{
    m_curPage = m_defaultPage;
}


void AddrSpaceMapper::initConnections()
{
    AddressableDevice::initConnections();

    REG_INPUT("page", AddrSpaceMapper::setCurPage);
}


uint8_t AddrSpaceMapper::readByte(int addr)
{
    if (m_pages[m_curPage])
        return m_pages[m_curPage]->readByte(addr + m_offsets[m_curPage]);
    else
        return 0xFF;
}


void AddrSpaceMapper::writeByte(int addr, uint8_t value)
{
    if (m_pages[m_curPage])
        m_pages[m_curPage]->writeByte(addr + m_offsets[m_curPage], value);
}


bool AddrSpaceMapper::setProperty(const string& propertyName, const EmuValuesList& values)
{
    if (AddressableDevice::setProperty(propertyName, values))
        return true;

    if (propertyName == "page" && values[0].isInt()) {
            attachPage(values[0].asInt(), static_cast<AddressableDevice*>(g_emulation->findObject(values[1].asString())), values[2].asInt());
            return true;
    } else if (propertyName == "defaultPage" && values[0].isInt() && values[0].asInt() >= 0 && values[0].asInt() < m_nPages) {
        m_defaultPage = values[0].asInt();
        return true;
    }

    return false;
}



AddrSpaceShifter::AddrSpaceShifter(AddressableDevice* as, int shift)
{
    m_as = as;
    m_shift = shift;
}


uint8_t AddrSpaceShifter::readByte(int addr)
{
    return m_as->readByte(addr >> m_shift);
}


void AddrSpaceShifter::writeByte(int addr, uint8_t value)
{
    m_as->writeByte(addr >> m_shift, value);
}



AddrSpaceInverter::AddrSpaceInverter(AddressableDevice* as)
{
    m_as = as;
}


uint8_t AddrSpaceInverter::readByte(int addr)
{
    return m_as->readByte(~addr);
}


void AddrSpaceInverter::writeByte(int addr, uint8_t value)
{
    m_as->writeByte(~addr, value);
}


void AddrSpaceWriteSplitter::writeByte(int addr, uint8_t value)
{
    m_as1->writeByte(addr, value);
    m_as2->writeByte(addr, value);
}


uint8_t AddrSpaceWriteSplitter::readByte(int addr)
{
    return m_as1->readByte(addr);
}


void AddrDecoder::addDevRead(int matchMask, int match, int resMask, AddressableDevice *addrDevice, int resShift, int devFirstAddr)
{
    DeviceInfo dev {addrDevice, matchMask, match, resMask, resShift, devFirstAddr};
    m_devRVector.push_back(dev);
}

void AddrDecoder::addDevWrite(int matchMask, int match, int resMask, AddressableDevice *addrDevice, int resShift, int devFirstAddr)
{
    DeviceInfo dev {addrDevice, matchMask, match, resMask, resShift, devFirstAddr};
    m_devWVector.push_back(dev);
}


void AddrDecoder::addDevice(int matchMask, int match, int resMask, AddressableDevice *addrDevice, int resShift, int devFirstAddr)
{
    addDevRead(matchMask, match, resMask, addrDevice, resShift, devFirstAddr);
    addDevWrite(matchMask, match, resMask, addrDevice, resShift, devFirstAddr);
}


bool AddrDecoder::setProperty(const std::string &propertyName, const EmuValuesList &values)
{
    if (AddressableDevice::setProperty(propertyName, values))
        return true;

    if (propertyName == "device" && values[1].isInt() && values[2].isInt()) {
        addDevice(values[1].asInt(), values[2].asInt(), values[3].asInt(), static_cast<AddressableDevice*>(g_emulation->findObject(values[0].asString())), values[4].asInt(), values[5].asInt());
        return true;
    } else if (propertyName == "readDevice" && values[1].isInt() && values[2].isInt()) {
        addDevRead(values[1].asInt(), values[2].asInt(), values[3].asInt(), static_cast<AddressableDevice*>(g_emulation->findObject(values[0].asString())), values[4].asInt(), values[5].asInt());
        return true;
    } else if (propertyName == "writeDevice" && values[1].isInt() && values[2].isInt()) {
        addDevWrite(values[1].asInt(), values[2].asInt(), values[3].asInt(), static_cast<AddressableDevice*>(g_emulation->findObject(values[0].asString())), values[4].asInt(), values[5].asInt());
        return true;
    }

    return false;

}

uint8_t AddrDecoder::readByte(int addr)
{
    for (auto& it: m_devRVector) {
        if ((addr & it.matchMask) == it.match)
            return it.device->readByte(((addr & it.resMask) >> it.resShift) + it.devFirstAddr);
    }
    return m_nullByte;
}


void AddrDecoder::writeByte(int addr, uint8_t value)
{
    for (auto& it: m_devWVector) {
        if ((addr & it.matchMask) == it.match) {
            it.device->writeByte(((addr & it.resMask) >> it.resShift) + it.devFirstAddr, value);
            break;
        }
    }
}


AddrSpaceSlicer::AddrSpaceSlicer(AddressableDevice* as, int pageSize)
{
    m_as = as;
    m_pageSize = pageSize;
}


bool AddrSpaceSlicer::setProperty(const string& propertyName, const EmuValuesList& values)
{
    if (AddressableDevice::setProperty(propertyName, values))
        return true;

    if (propertyName == "page" && values[0].isInt()) {
        m_curPage = values[0].asInt();
        return true;
    } else if (propertyName == "defaultPage" && values[0].isInt()) {
        m_defaultPage = values[0].asInt();
        return true;
    }

    return false;
}


void AddrSpaceSlicer::reset()
{
    m_curPage = m_defaultPage;
}


void AddrSpaceSlicer::setCurPage(int page)
{
        m_curPage = page;
}


void AddrSpaceSlicer::initConnections()
{
    AddressableDevice::initConnections();
    REG_INPUT("page", AddrSpaceSlicer::setCurPage);
}


uint8_t AddrSpaceSlicer::readByte(int addr)
{
    return m_as->readByte(addr + m_curPage * m_pageSize);
}


void AddrSpaceSlicer::writeByte(int addr, uint8_t value)
{
    m_as->writeByte(addr + m_curPage * m_pageSize, value);
}
