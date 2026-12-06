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

#include <QAbstractScrollArea>
#include <QContextMenuEvent>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QMenu>
#include <QPalette>
#include <QSettings>
#include <QStringList>

#include "qtDbgStyle.h"
#include "qtDbgCompat.h"


const int DbgFontOptions::c_minSize;
const int DbgFontOptions::c_maxSize;
const int DbgFontOptions::c_minLineSpacing;
const int DbgFontOptions::c_maxLineSpacing;


namespace {

const char* c_familyKey = "debugger/fontFamily";
const char* c_sizeKey = "debugger/fontSize";
const char* c_lineSpacingKey = "debugger/lineSpacing";

bool g_optionsLoaded = false;
DbgFontOptions g_options;
QFont g_font;

void loadOptions()
{
    if (g_optionsLoaded)
        return;
    g_optionsLoaded = true;
    QSettings settings;
    g_options.family = settings.value(c_familyKey).toString();
    g_options.size = qBound(DbgFontOptions::c_minSize, settings.value(c_sizeKey, 10).toInt(),
                            DbgFontOptions::c_maxSize);
    g_options.lineSpacing = qBound(DbgFontOptions::c_minLineSpacing, settings.value(c_lineSpacingKey, 100).toInt(),
                                   DbgFontOptions::c_maxLineSpacing);
    // a font that isn't installed any more
    if (!g_options.family.isEmpty() && !dbgMonospaceFamilies().contains(g_options.family))
        g_options.family.clear();
    g_font = dbgCreateFont(g_options);
}

} // namespace


// The embedded Hack font, or the family of the system fixed font if it can't be loaded
QString dbgBuiltinFontFamily()
{
    static QString family;
    if (family.isEmpty()) {
        int id = QFontDatabase::addApplicationFont(":/fonts/Hack-Regular.ttf");
        QStringList families = id >= 0 ? QFontDatabase::applicationFontFamilies(id) : QStringList();
        family = families.isEmpty() ? QFontDatabase::systemFont(QFontDatabase::FixedFont).family() : families.first();
    }
    return family;
}


QStringList dbgMonospaceFamilies()
{
    QString builtin = dbgBuiltinFontFamily();
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QStringList all = QFontDatabase::families();
    auto isFixed = [](const QString& family) {return QFontDatabase::isFixedPitch(family);};
#else
    QFontDatabase db;
    QStringList all = db.families();
    auto isFixed = [&db](const QString& family) {return db.isFixedPitch(family);};
#endif
    QStringList res;
    for (const QString& family : all)
        // "@..." are the vertical variants of the CJK fonts on Windows
        if (family != builtin && !family.startsWith('@') && isFixed(family))
            res.append(family);
    res.sort(Qt::CaseInsensitive);
    return res;
}


QFont dbgCreateFont(const DbgFontOptions& options)
{
    QFont font(options.family.isEmpty() ? dbgBuiltinFontFamily() : options.family);
    font.setStyleHint(QFont::TypeWriter);
    font.setPointSize(options.size);
    return font;
}


QFont dbgFont()
{
    loadOptions();
    return g_font;
}


DbgFontOptions dbgFontOptions()
{
    loadOptions();
    return g_options;
}


void dbgSetFontOptions(const DbgFontOptions& options)
{
    loadOptions();
    g_options = options;
    g_font = dbgCreateFont(options);
    QSettings settings;
    settings.setValue(c_familyKey, options.family);
    settings.setValue(c_sizeKey, options.size);
    settings.setValue(c_lineSpacingKey, options.lineSpacing);
    emit dbgFontNotifier()->fontChanged();
}


DbgFontNotifier* dbgFontNotifier()
{
    static DbgFontNotifier notifier;
    return &notifier;
}


DbgMetrics::DbgMetrics(const QFont& font)
    : DbgMetrics(font, dbgFontOptions().lineSpacing)
{
}


DbgMetrics::DbgMetrics(const QFont& font, int lineSpacing)
{
    QFontMetrics fm(font);
    charWidth = dbgTextWidth(fm, "0");
    lineHeight = (fm.height() * lineSpacing + 50) / 100;
    ascent = fm.ascent() + (lineHeight - fm.height()) / 2;
}


QColor dbgMixColors(const QColor& c1, const QColor& c2, double k)
{
    return QColor::fromRgbF(c1.redF() * (1 - k) + c2.redF() * k,
                            c1.greenF() * (1 - k) + c2.greenF() * k,
                            c1.blueF() * (1 - k) + c2.blueF() * k);
}


QColor dbgStaleColor(const DbgColors& colors, const QColor& color)
{
    return dbgMixColors(color, colors.staleBackground, 0.4);
}


DbgColors::DbgColors(const QPalette& palette)
{
    dark = qGray(palette.color(QPalette::Window).rgb()) < 128;

    background = palette.color(QPalette::Base);
    text = palette.color(QPalette::Text);
    dimText = dbgMixColors(text, background, 0.4);
    // shifted to the text color: darker in a light theme, lighter in a dark one, where a darker
    // background (the window color) hardly differs from the normal one
    staleBackground = dbgMixColors(background, text, dark ? 0.1 : 0.06);
    staleText = palette.color(QPalette::Disabled, QPalette::Text);
    staleDimText = dbgMixColors(staleText, staleBackground, 0.4);

    if (!dark) {
        pcBackground = QColor(0xC8, 0xDF, 0xF5);
        pcMarker = QColor(0x1E, 0x6F, 0xD0);
        cursorBackground = QColor(0xEE, 0xF4, 0xFB);
        cursorFrame = QColor(0x38, 0x74, 0xC8);
        staleCursorFrame = QColor(0xA8, 0xC4, 0xE6);
        changedText = QColor(0xC8, 0x00, 0x00);
        breakpoint = QColor(0xDC, 0x32, 0x32);
        externalBreakpoint = QColor(0xE6, 0x8C, 0x00);
    } else {
        pcBackground = QColor(0x26, 0x4F, 0x78);
        pcMarker = QColor(0x4F, 0xA3, 0xFF);
        cursorBackground = QColor(0x33, 0x39, 0x40);
        cursorFrame = QColor(0x6A, 0x9B, 0xD8);
        staleCursorFrame = QColor(0x4A, 0x5A, 0x6A);
        changedText = QColor(0xFF, 0x78, 0x64);
        breakpoint = QColor(0xF0, 0x48, 0x48);
        externalBreakpoint = QColor(0xFF, 0xA0, 0x28);
    }

    stalePcBackground = dbgMixColors(staleBackground, pcBackground, 0.5);
}


void dbgShowContextMenu(QAbstractScrollArea* view, QContextMenuEvent* event, const QRect& cursorRect)
{
    if (view->actions().isEmpty())
        return;
    QPoint pos = event->globalPos();
    if (event->reason() == QContextMenuEvent::Keyboard) {
        QWidget* viewport = view->viewport();
        QRect rect = cursorRect.intersected(viewport->rect());
        pos = viewport->mapToGlobal(rect.isEmpty() ? viewport->rect().center() : rect.bottomLeft() + QPoint(0, 1));
    }
    QMenu::exec(view->actions(), pos, nullptr, view);
    event->accept();
}
