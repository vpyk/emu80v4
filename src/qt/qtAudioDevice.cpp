/*
 *  Emu80 v. 4.x
 *  © Viktor Pykhonin <pyk@mail.ru>, 2017-2024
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

#include "qtAudioDevice.h"
#include <cmath>


void EmuAudioIoDevice::start(int sampleRate)
{
    m_rate = sampleRate;
    m_windowFrames = 0;
    m_minQueued = capacity;
    // Фильтр верхних частот первого порядка с частотой среза 10 Гц.
    m_dcFactor = sampleRate > 0 ? 1.0 - std::exp(-2.0 * 3.141592653589793 * 10 / sampleRate) : 0;
    m_dc[0] = m_dc[1] = 0;
    open(QIODevice::ReadOnly | QIODevice::Unbuffered);
}


void EmuAudioIoDevice::stop()
{
    close();
    QMutexLocker lock(&m_mutex);
    m_first = m_count = m_offset = 0;
    m_lastSample = 0;
}


qint64 EmuAudioIoDevice::readData(char *data, qint64 maxSize)
{
    QMutexLocker lock(&m_mutex);
    // Qt может запросить сразу несколько периодов. Короткое чтение
    // оставляет часть выходного буфера пустой до следующего вызова.
    for (qint64 written = 0; written < maxSize;) {
        if (!m_count) {
            m_buf[m_first] = m_lastSample;
            m_count = 1;
        }
        // Убираем постоянный уровень в том числе при удержании последнего
        // отсчёта. При дробном чтении обрабатываем каждый кадр только один раз.
        if (!m_offset && m_dcFactor) {
            int16_t channels[2];
            memcpy(channels, &m_buf[m_first], sizeof(channels));
            for (int i = 0; i < 2; ++i) {
                const double delta = channels[i] - m_dc[i];
                m_dc[i] += m_dcFactor * delta;
                channels[i] = int16_t(qBound(-32768, qRound(delta), 32767));
            }
            memcpy(&m_buf[m_first], channels, sizeof(channels));
        }
        const int n = int(qMin<qint64>(sizeof(uint32_t) - m_offset, maxSize - written));
        memcpy(data + written, reinterpret_cast<const char*>(&m_buf[m_first]) + m_offset, n);
        written += n;
        m_offset += n;
        if (m_offset == sizeof(uint32_t)) {
            m_offset = 0;
            m_first = (m_first + 1) % capacity;
            --m_count;
            if (m_rate > 0) ++m_windowFrames;
        }
    }
    // После паузы эмулятор догоняет часы и приносит звук за время,
    // которое Qt уже проиграл. Несколько запросов Qt могут идти подряд,
    // поэтому оцениваем только устойчивый остаток за 100 мс вывода.
    if (m_rate > 0) {
        m_minQueued = qMin(m_minQueued, m_count - int(m_offset != 0));
        if (m_windowFrames >= m_rate / 10) {
            if (m_minQueued > m_rate / 60)
                discardFrames(m_minQueued - m_rate / 125); // оставляем 8 мс
            m_minQueued = capacity;
            m_windowFrames = 0;
        }
    }
    return maxSize;
}


void EmuAudioIoDevice::discardFrames(int count)
{
    // Начатый кадр уже прошёл фильтр. Остаток выдадим без изменений.
    const int start = m_first + int(m_offset != 0);
    // Сводим соседние участки за 2 мс до удаления постоянной составляющей.
    const int fade = qMin(m_rate / 500, m_count - count - int(m_offset != 0));
    for (int i = 0; i < fade; ++i) {
        int16_t from[2], to[2];
        auto& dest = m_buf[(start + count + i) % capacity];
        memcpy(from, &m_buf[(start + i) % capacity], sizeof(from));
        memcpy(to, &dest, sizeof(to));
        for (int ch = 0; ch < 2; ++ch)
            to[ch] = int16_t((from[ch] * (fade - i) + to[ch] * i) / fade);
        memcpy(&dest, to, sizeof(to));
    }
    const int next = (m_first + count) % capacity;
    if (m_offset)
        m_buf[next] = m_buf[m_first];
    m_first = next;
    m_count -= count;
}


qint64 EmuAudioIoDevice::bytesAvailable() const
{
    // При нехватке данных удерживаем последний уровень.
    return sizeof(m_buf) + QIODevice::bytesAvailable();
}


void EmuAudioIoDevice::addSample(int16_t sample)
{
    addSample(sample, sample);
}


void EmuAudioIoDevice::addSample(int16_t leftSample, int16_t rightSample)
{
    QMutexLocker lock(&m_mutex);
    m_lastSample = (uint32_t(uint16_t(rightSample)) << 16) | uint16_t(leftSample);
    if (m_count == capacity && m_rate > 0) {
        discardFrames(qBound(1, m_rate / 200, capacity / 2));
        m_minQueued = 0;
    }
    if (m_count < capacity) {
        m_buf[(m_first + m_count) % capacity] = m_lastSample;
        ++m_count;
    }
}
