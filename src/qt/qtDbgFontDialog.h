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

#ifndef QTDBGFONTDIALOG_H
#define QTDBGFONTDIALOG_H

#include <QDialog>
#include <QFrame>

#include "qtDbgStyle.h"

class QComboBox;
class QPushButton;
class QSpinBox;


// Sample lines of the code and the dump in a font with a line spacing
class DbgFontPreview : public QFrame
{
public:
    explicit DbgFontPreview(QWidget* parent = nullptr);

    void setOptions(const DbgFontOptions& options);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    DbgFontOptions m_options;
    QFont m_font;
};


// The font, size and line spacing of the debugger panels, for all platforms.
// OK and Apply apply them to all debugger windows at once.
class DbgFontDialog : public QDialog
{
    Q_OBJECT

public:
    explicit DbgFontDialog(QWidget* parent = nullptr);

    void accept() override;

private slots:
    void onChanged();
    void onApply();
    void onDefaults();

private:
    QComboBox* m_familyCombo;
    QSpinBox* m_sizeSpin;
    QSpinBox* m_lineSpacingSpin;
    DbgFontPreview* m_preview;
    QPushButton* m_applyButton;

    DbgFontOptions options();
    void setOptions(const DbgFontOptions& options);
};


#endif // QTDBGFONTDIALOG_H
