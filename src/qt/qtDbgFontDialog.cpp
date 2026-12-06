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

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include "qtDbgFontDialog.h"


namespace {

// a code line (at PC), code lines and dump lines; the address (4 chars) is dimmed
const char* const c_previewLines[] = {
    "F800  C3 36 F8     JMP  F836",
    "F803  C3 63 FE     JMP  FE63",
    "F806  C3 98 FB     JMP  FB98",
    "",
    "7600  2A 2A 2A 20 45 4D 55 38  *** EMU8",
    "7608  30 20 2A 2A 2A 00 FF 7F  0 ***...",
};

const int c_previewLineCount = int(sizeof(c_previewLines) / sizeof(c_previewLines[0]));
const int c_previewMargin = 4;

} // namespace


//##### DbgFontPreview ####

DbgFontPreview::DbgFontPreview(QWidget* parent)
    : QFrame(parent)
{
    setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
}


void DbgFontPreview::setOptions(const DbgFontOptions& options)
{
    m_options = options;
    m_font = dbgCreateFont(options);
    updateGeometry();
    update();
}


QSize DbgFontPreview::sizeHint() const
{
    DbgMetrics metrics(m_font, m_options.lineSpacing);
    int frame = frameWidth() * 2 + c_previewMargin * 2;
    return QSize(metrics.charWidth * 42 + frame, metrics.lineHeight * c_previewLineCount + frame);
}


// the dialog grows with the sample lines, which are not cut
QSize DbgFontPreview::minimumSizeHint() const
{
    return sizeHint();
}


void DbgFontPreview::paintEvent(QPaintEvent* event)
{
    DbgColors colors(palette());
    DbgMetrics metrics(m_font, m_options.lineSpacing);
    {
        QPainter painter(this);
        QRect rect = contentsRect();
        painter.fillRect(rect, colors.background);
        painter.setFont(m_font);
        int x = rect.left() + c_previewMargin;
        int y = rect.top() + c_previewMargin;
        for (int i = 0; i < c_previewLineCount; i++, y += metrics.lineHeight) {
            QString line = QString::fromLatin1(c_previewLines[i]);
            if (i == 0) // the PC line shows the line height
                painter.fillRect(rect.left(), y, rect.width(), metrics.lineHeight, colors.pcBackground);
            painter.setPen(colors.dimText);
            painter.drawText(x, y + metrics.ascent, line.left(4));
            painter.setPen(colors.text);
            painter.drawText(x + metrics.charWidth * 6, y + metrics.ascent, line.mid(6));
        }
    }
    QFrame::paintEvent(event); // the frame over the background
}


//##### DbgFontDialog ####

DbgFontDialog::DbgFontDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Debugger font"));

    m_familyCombo = new QComboBox(this);
    m_familyCombo->addItem(tr("Built-in (%1)").arg(dbgBuiltinFontFamily()), QString());
    for (const QString& family : dbgMonospaceFamilies())
        m_familyCombo->addItem(family, family);

    m_sizeSpin = new QSpinBox(this);
    m_sizeSpin->setRange(DbgFontOptions::c_minSize, DbgFontOptions::c_maxSize);

    m_lineSpacingSpin = new QSpinBox(this);
    m_lineSpacingSpin->setRange(DbgFontOptions::c_minLineSpacing, DbgFontOptions::c_maxLineSpacing);
    m_lineSpacingSpin->setSingleStep(5);
    m_lineSpacingSpin->setSuffix("%");

    m_preview = new DbgFontPreview(this);

    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel |
                                                     QDialogButtonBox::Apply | QDialogButtonBox::RestoreDefaults,
                                                     this);
    m_applyButton = buttons->button(QDialogButtonBox::Apply);
    connect(buttons, &QDialogButtonBox::accepted, this, &DbgFontDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_applyButton, &QPushButton::clicked, this, &DbgFontDialog::onApply);
    connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked,
            this, &DbgFontDialog::onDefaults);

    QFormLayout* form = new QFormLayout;
    form->addRow(tr("Font:"), m_familyCombo);
    form->addRow(tr("Size:"), m_sizeSpin);
    form->addRow(tr("Line spacing:"), m_lineSpacingSpin);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(m_preview);
    layout->addStretch(1);
    layout->addWidget(buttons);

    setOptions(dbgFontOptions());

    connect(m_familyCombo, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, &DbgFontDialog::onChanged);
    connect(m_sizeSpin, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
            this, &DbgFontDialog::onChanged);
    connect(m_lineSpacingSpin, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
            this, &DbgFontDialog::onChanged);
    onChanged();
    m_familyCombo->setFocus();
}


DbgFontOptions DbgFontDialog::options()
{
    DbgFontOptions options;
    options.family = m_familyCombo->currentData().toString();
    options.size = m_sizeSpin->value();
    options.lineSpacing = m_lineSpacingSpin->value();
    return options;
}


void DbgFontDialog::setOptions(const DbgFontOptions& options)
{
    int index = m_familyCombo->findData(options.family);
    m_familyCombo->setCurrentIndex(index >= 0 ? index : 0);
    m_sizeSpin->setValue(options.size);
    m_lineSpacingSpin->setValue(options.lineSpacing);
}


void DbgFontDialog::onChanged()
{
    DbgFontOptions current = options();
    DbgFontOptions applied = dbgFontOptions();
    m_preview->setOptions(current);
    m_applyButton->setEnabled(current.family != applied.family || current.size != applied.size ||
                              current.lineSpacing != applied.lineSpacing);
}


void DbgFontDialog::onApply()
{
    dbgSetFontOptions(options());
    onChanged();
}


void DbgFontDialog::onDefaults()
{
    setOptions(DbgFontOptions());
}


void DbgFontDialog::accept()
{
    if (m_applyButton->isEnabled())
        onApply();
    QDialog::accept();
}
