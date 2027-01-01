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

#ifndef QTAUDIODEVICE_H
#define QTAUDIODEVICE_H

#include <QIODevice>
#include <QMutex>
#include <functional>

class EmuAudioIoDevice : public QIODevice
{
    Q_OBJECT

    public:
        bool isSequential() const override {return true;}

        struct OutputBuffer {
            int freeBytes;
            int periodBytes;
        };
        void setOutputBufferQuery(const std::function<OutputBuffer()>& query) {m_queryOutput = query;}

        void addSample(int16_t sample); // mono
        void addSample(int16_t leftSample, int16_t rightSample); //stereo

        void start(int sampleRate = 0, bool trimLatency = true);
        void stop();

#if defined(Q_OS_WIN) && QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    public slots:
        // The callback arrives as quintptr: the string-based invokeMethod
        // works with Qt 5.6, while the functor overload requires Qt 5.10.
        void runCallback(quintptr callback);
#endif

    protected:
        qint64 readData(char* data, qint64 maxSize) override;
        qint64 writeData(const char*, qint64) override {return 0;}
        qint64 bytesAvailable() const override;

    private:
        // Enough space for 80 ms of stereo at 96 kHz.
        static constexpr int capacity = 8192;
        void discardFrames(int count);

        std::function<OutputBuffer()> m_queryOutput;
        QMutex m_mutex;
        uint32_t m_buf[capacity];
        int m_first = 0;
        int m_count = 0;
        int m_offset = 0;
        uint32_t m_lastSample = 0;

        int m_maxCount = capacity;
        int m_windowSize = 0;
        int m_windowFrames = 0;
        int m_minQueued = capacity;
        int m_trimThreshold = 0;
        int m_targetCount = 0;
        int m_dropCount = 0;
        int m_fadeFrames = 0;

        double m_dc[2] = {};
        double m_dcFactor = 0;
};


#endif // QTAUDIODEVICE_H
