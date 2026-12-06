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

// Common look of the Qt debugger panels: font, metrics and colors

#ifndef QTDBGSTYLE_H
#define QTDBGSTYLE_H

#include <QColor>
#include <QFont>
#include <QObject>
#include <QString>
#include <QStringList>

class QAbstractScrollArea;
class QContextMenuEvent;
class QPalette;
class QRect;


// The font of the debugger panels (monospace)
QFont dbgFont();


// The font options, common for all platforms (saved in the Qt settings)
struct DbgFontOptions {
    QString family;     // empty: the built-in font
    int size = 10;      // points
    int lineSpacing = 100; // percent of the font height

    static const int c_minSize = 7;
    static const int c_maxSize = 20;
    static const int c_minLineSpacing = 100;
    static const int c_maxLineSpacing = 150;
};

DbgFontOptions dbgFontOptions();
QString dbgBuiltinFontFamily();
// the installed monospace fonts except the built-in one, sorted
QStringList dbgMonospaceFamilies();
// the font of the options, without the line spacing
QFont dbgCreateFont(const DbgFontOptions& options);
// Saves the options and applies them to all debugger windows (via dbgFontNotifier)
void dbgSetFontOptions(const DbgFontOptions& options);


// Notifies the panels of a font or line spacing change: they take dbgFont() and
// DbgMetrics again
class DbgFontNotifier : public QObject
{
    Q_OBJECT

signals:
    void fontChanged();
};

DbgFontNotifier* dbgFontNotifier();


// Character cell of a monospace font; the line height includes the line spacing,
// the ascent places the text in the middle of the line
struct DbgMetrics {
    int charWidth;
    int lineHeight;
    int ascent;

    explicit DbgMetrics(const QFont& font);
    DbgMetrics(const QFont& font, int lineSpacing);
};


// Colors of the debugger panels. The background and text come from the palette;
// the accent colors have a light and a dark theme set. The theme is dark if the
// window color of the palette is dark (as in the main window).
//
// "Stale" colors show the data of the last stop while the emulation runs.
struct DbgColors {
    bool dark;

    QColor background;
    QColor text;
    QColor dimText;             // secondary text: addresses, bytes
    QColor staleBackground;
    QColor staleText;
    QColor staleDimText;

    QColor pcBackground;        // the line or value at PC
    QColor stalePcBackground;
    QColor pcMarker;            // PC arrow
    QColor cursorBackground;    // the cursor line in a focused panel
    QColor cursorFrame;         // the cursor frame, focused or not (no background then)
    QColor staleCursorFrame;    // the cursor frame while running
    QColor changedText;         // values changed since the previous stop
    QColor breakpoint;          // breakpoint of the UI
    QColor externalBreakpoint;  // breakpoint of an external client (MCP)

    // Colors for the run state
    const QColor& bg(bool stale) const {return stale ? staleBackground : background;}
    const QColor& fg(bool stale) const {return stale ? staleText : text;}
    const QColor& dimFg(bool stale) const {return stale ? staleDimText : dimText;}
    const QColor& pcBg(bool stale) const {return stale ? stalePcBackground : pcBackground;}

    explicit DbgColors(const QPalette& palette);
};


// Linear mix of two colors: k = 0 gives c1, k = 1 gives c2
QColor dbgMixColors(const QColor& c1, const QColor& c2, double k);

// Colors with the outdated look applied (a breakpoint marker while running etc.)
QColor dbgStaleColor(const DbgColors& colors, const QColor& color);

// Shows the context menu of a view from its actions: at the mouse pointer, or under
// the cursor (cursorRect, in viewport coordinates) when opened from the keyboard
void dbgShowContextMenu(QAbstractScrollArea* view, QContextMenuEvent* event, const QRect& cursorRect);


#endif // QTDBGSTYLE_H
