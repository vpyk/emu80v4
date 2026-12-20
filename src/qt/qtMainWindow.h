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

#ifndef QTMAINWINDOW_H
#define QTMAINWINDOW_H

#include <QMainWindow>
#include <QLabel>
#include <QTimer>
#include <QToolButton>
#include <QMap>
#include <QShortcut>

#include "../PalKeys.h"
#include "../EmuTypes.h"

class PalWindow;
class PaintWidget;
class SettingsDialog;


const int LAST_FILES_QTY = 7;
const int LAST_PLATFORMS_QTY = 5;

class LastFileList
{
public:
    LastFileList(const QString& type) : m_type(type) {}

    void setPlatformName(const QString& name);
    void addToLastFiles(const QString& fileName);
    int getSize() {return m_list.size();}
    QString getLastFile();
    void tuneActions(QAction** actions);

private:
    QString m_platform;
    QString m_type;
    QList<QString> m_list;
    bool m_loaded = false;

    QString getKeyPrefix();
    void loadLastFiles();
    void saveLastFiles();
};


class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = 0);
    ~MainWindow();

    //inline RenderHelper* getHelper() {return m_helper;}
    inline PaintWidget* getPaintWidget() {return m_paintWidget;}

    void incFrameCount();

    void setPalWindow(PalWindow* palWindow);
    PalWindow* getPalWindow() {return m_windowType != EWT_UNDEFINED ? m_palWindow : nullptr;}
    void showWindow();
    void hideWindow();
    void checkIfWindowIsVisible();

    void mouseClick(int x, int y, PalMouseKey key);
    void mouseDrag(bool pressed, int x, int y);
    bool mouseMove(int x, int y, int buttons);
    void mouseMoveRelative(int dx, int dy, int buttons);
    void mouseWheel(int steps);
    bool isEmuMouseActive();
    bool isEmuMouseRelative();
    bool isEmuMouseOverPicture(int x, int y);
    void releaseEmuMouseCapture();

    void setClientSize(int width, int height);
    void setAutoresizeFlag(bool autoresize);
    void adjustClientSize();
    void setFullScreen(bool fullscreen);

    void updateConfig();
    void updateActions();

    std::string getPlatformObjectName() {return m_platformName;}
    std::string getPlatformGroupName() {return m_platformGroupName;}

    void setSmoothingAndShader(SmoothingType smoothing, const std::string& shaderName);
    const QStringList& getShaderList() {return m_shaderList;}

protected:
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent* event) override;
    void keyPressEvent(QKeyEvent* evt) override;
    void keyReleaseEvent(QKeyEvent* evt) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private slots:
    void onFpsTimer();
    void onQuit();

    void onLoad();
    void onLoadRun();
    void onLoadWav();
    void onReset();
    void onPause();
    void onMaxSpeed();
    void onForwardOn();
    void onFullThrottleOn();
    void onForwardOff();
    void onSpeedUp();
    void onSpeedDown();
    void onSpeedUpFine();
    void onSpeedDownFine();
    void onSpeedNormal();
    void onDebug();
    void onColorMode();
    void onColorSelect();
    void onPreset();
    void on1x();
    void on2x();
    void on3x();
    void on4x();
    void on5x();
    void on15x();
    void on25x();
    void onFit();
    void onPreserveSize();
    void onFullscreen();
    void onFullwindow();
    void onExit();
    void onWriteMode();
    void onDiskA();
    void onUnmountDiskA();
    void onDiskALastFiles();
    void onAutoMountDiskA();
    void onDiskB();
    void onUnmountDiskB();
    void onDiskBLastFiles();
    void onAutoMountDiskB();
    void onDiskC();
    void onUnmountDiskC();
    void onDiskCLastFiles();
    void onAutoMountDiskC();
    void onDiskD();
    void onUnmountDiskD();
    void onDiskDLastFiles();
    void onAutoMountDiskD();
    void onHdd();
    void onUnmountHdd();
    void onHddLastFiles();
    void onAutoMountHdd();
    void onCrop();
    void onAspect();
    void onWideScreen();
    void onFont();
    void onSmoothing();
    void onSmoothingSelect();
    void onShaderSelect();
    void onDesaturate();
    void onPlatform();
    void onPlatformConfig();
    void onPlatformSelect();
    void onTapeHook();
    void onPrinterCapture();
    void onMuteTape();
    void onScreenshot();
    void onCopyImage();
    void onCopyText();
    void onPaste();
    void onSettings();
    void onPlatformHelp();
    void onAbout();
    void onQwerty();
    void onJcuken();
    void onSmart();
    void onResetPlatform();
    void onResetAll();
    void onMute();
    void onFastReset();
    void onMouseCapture();
    void onEdd();
    void onEddSave();
    void onEddSaveAs();
    void onEddUnassign();
    void onEddAutoLoad();
    void onEddAutoSave();
    void onEddLastFiles();
    void onEdd2();
    void onEdd2Save();
    void onEdd2SaveAs();
    void onEdd2Unassign();
    void onEdd2AutoLoad();
    void onEdd2AutoSave();
    void onEdd2LastFiles();
    void onLoadRunLastFiles();
    void onLoadLastFiles();

    void onDbgRun();
    void onDbgStep();
    void onDbgOver();
    void onDbgOut();
    void onDbgHere();
    void onDbgSkip();
    void onDbgBreakpoint();
    void onDbgSaveMem();
    void onDbgMnemo();
    void onDbgMini();

    void onDbgCode();
    void onDbgData();
    void onDbgRegs();
    void onDbgFlags();
    void onDbgAddr();
    void onDbgEdit();

    void onDbgSmoothing();

    void onShiftF10();

    void onFixedPreset(int w, int h);

private:
    PaintWidget* m_paintWidget;
    PalWindow* m_palWindow = nullptr;
    EmuWindowType m_windowType;
    QLabel* m_fpsLabel;
    QLabel* m_speedLabel;
    QLabel* m_crtModeLabel;
    QLabel* m_dmaTimeLabel;
#ifdef MCP_SERVER
    QLabel* m_mcpLabel = nullptr;
#endif
    QLabel* m_imageSizeLabel;
    QLabel* m_kbdLabel;
    QLabel* m_colorLabel;
    QLabel* m_tapeLabel;
    QLabel* m_wavLabel;
    QLabel* m_prnLabel;
    QLabel* m_pasteLabel;
    void createActions();
    QMenu* createWriteModeMenu(QMenu* parentMenu, const QString& driveProperty);
    void updateWriteModeMenu(QMenu* menu, const QString& mode);
    void fillPlatformListMenu();
    void fillShaderListMenu();
    void tuneMenu();
    void createDebugActions();
    PalKeyCode translateKey(QKeyEvent* evt);
    void saveConfig();
    void savePosition();
    void updateLastFiles();
    void updateLastPlatforms(QString platform);
    void updateMountToolTip(QAction* action, const QString& fileName);
    void updateSmoothing();

    QStringList m_shaderList;

    LastFileList m_loaderLastFiles = LastFileList("loader");
    LastFileList m_fddLastFiles = LastFileList("fdd");
    LastFileList m_hddLastFiles = LastFileList("hdd");
    LastFileList m_eddLastFiles = LastFileList("edd");

    QMap<QString, QString> m_platformNames;
    QTimer m_fpsTimer;
    int m_frameCount = 0;
    int m_fpsTimerCnt = 0;
    uint64_t m_firstFpsCoutnerFrameTime = 0;
    uint64_t m_lastFpsCoutnerFrameTime = 0;
    bool m_controlsCreated = false;
    bool m_fullscreenMode = false;

    std::string m_platformName;
    std::string m_platformGroupName;

    int m_clientWidth = 1;
    int m_clientHeight = 1;
    bool m_autoResizeFlag = false;

    bool m_disableResizing = true;
    bool m_showFirstTime = true;
    QRect m_hiddenWindowGeometry = {0, 0, 0, 0};

    QRect m_savedGeometry = {0, 0, 0, 0};

    SettingsDialog* m_settingsDialog = nullptr;

    bool m_darkTheme = false;

    QIcon m_diskAOnIcon             = QIcon(":/icons/disk_a.png");
    QIcon m_diskAOffIcon            = QIcon(":/icons/disk_a_off.png");
    QIcon m_diskBOnIcon             = QIcon(":/icons/disk_b.png");
    QIcon m_diskBOffIcon            = QIcon(":/icons/disk_b_off.png");
    QIcon m_diskCOnIcon             = QIcon(":/icons/disk_c.png");
    QIcon m_diskCOffIcon            = QIcon(":/icons/disk_c_off.png");
    QIcon m_diskDOnIcon             = QIcon(":/icons/disk_d.png");
    QIcon m_diskDOffIcon            = QIcon(":/icons/disk_d_off.png");
    QIcon m_hddOnIcon               = QIcon(":/icons/hdd_on.png");
    QIcon m_hddOffIcon              = QIcon(":/icons/hdd.png");
    QIcon m_eddOnIcon               = QIcon(":/icons/edd_on.png");
    QIcon m_eddOffIcon              = QIcon(":/icons/edd.png");
    QIcon m_edd2OnIcon              = QIcon(":/icons/edd2_on.png");
    QIcon m_edd2OffIcon             = QIcon(":/icons/edd2.png");
    QIcon m_smoothingNearestIcon;
    QIcon m_smoothingBilinearIcon;
    QIcon m_smoothingSharpIcon;
    QIcon m_presetIcon;
    QIcon m_1xIcon;
    QIcon m_2xIcon;
    QIcon m_3xIcon;
    QIcon m_4xIcon;
    QIcon m_5xIcon;
    QIcon m_15xIcon;
    QIcon m_25xIcon;
    QIcon m_384Icon;
    QIcon m_480Icon;
    QIcon m_576Icon;
    QIcon m_600Icon;
    QIcon m_720Icon;
    QIcon m_768Icon;
    QIcon m_864Icon;
    QIcon m_960Icon;
    QIcon m_1080Icon;
    QIcon m_resizableIcon;
    QIcon m_shaderIcon;

    QMenu* m_loadRunMenu = nullptr;
    QMenu* m_loadMenu = nullptr;
    QMenu* m_colorModeMenu = nullptr;
    QMenu* m_platformListMenu = nullptr;
    QMenu* m_smoothingMenu = nullptr;
    QMenu* m_presetMenu = nullptr;
    QMenu* m_diskAMenu = nullptr;
    QMenu* m_diskBMenu = nullptr;
    QMenu* m_diskCMenu = nullptr;
    QMenu* m_diskDMenu = nullptr;
    QMenu* m_hddMenu = nullptr;
    QMenu* m_diskAWriteModeMenu = nullptr;
    QMenu* m_diskBWriteModeMenu = nullptr;
    QMenu* m_diskCWriteModeMenu = nullptr;
    QMenu* m_diskDWriteModeMenu = nullptr;
    QMenu* m_hddWriteModeMenu = nullptr;
    QMenu* m_eddMenu = nullptr;
    QMenu* m_edd2Menu = nullptr;
    QMenu* m_shaderListMenu = nullptr;
    QMenu* m_fixedPresetMenu = nullptr;

    QMenuBar* m_menuBar = nullptr;
    QToolBar* m_toolBar = nullptr;
    QStatusBar* m_statusBar = nullptr;

    QToolButton* m_layoutButton;
    QToolButton* m_presetButton;

    QAction* m_loadAction;
    QAction* m_loadMenuAction;
    QAction* m_loadRunAction;
    QAction* m_loadRunMenuAction;
    QAction* m_loadWavAction;
    QAction* m_diskAAction;
    QAction* m_diskAMenuAction;
    QAction* m_diskAUnmountAction;
    QAction* m_diskAAutoMountAction;
    QAction* m_diskBAction;
    QAction* m_diskBMenuAction;
    QAction* m_diskBUnmountAction;
    QAction* m_diskBAutoMountAction;
    QAction* m_diskCAction;
    QAction* m_diskCMenuAction;
    QAction* m_diskCUnmountAction;
    QAction* m_diskCAutoMountAction;
    QAction* m_diskDAction;
    QAction* m_diskDMenuAction;
    QAction* m_diskDUnmountAction;
    QAction* m_diskDAutoMountAction;
    QAction* m_hddAction;
    QAction* m_hddMenuAction;
    QAction* m_hddUnmountAction;
    QAction* m_hddAutoMountAction;
    QAction* m_eddAction;
    QAction* m_eddMenuAction;
    QAction* m_eddUnassignAction;
    QAction* m_eddAutoLoadAction;
    QAction* m_eddAutoSaveAction;
    QAction* m_eddSaveAction;
    QAction* m_eddSaveAsAction;
    QAction* m_edd2Action;
    QAction* m_edd2MenuAction;
    QAction* m_edd2UnassignAction;
    QAction* m_edd2AutoLoadAction;
    QAction* m_edd2AutoSaveAction;
    QAction* m_edd2SaveAction;
    QAction* m_edd2SaveAsAction;
    QAction* m_toolBarFileSeparator;
    QAction* m_menuDiskSeparator;
    QAction* m_menuHddSeparator;
    QAction* m_toolbarDiskSeparator;
    QAction* m_menuEddSeparator;
    QAction* m_exitAction;
    QAction* m_platformSelectAction;
    QAction* m_platformConfigAction;
    QAction* m_resetAction;
    QAction* m_pauseAction;
    QAction* m_maxSpeedAction;
    QAction* m_forwardAction;
    QAction* m_speedUpAction;
    QAction* m_speedDownAction;
    QAction* m_speedUpFineAction;
    QAction* m_speedDownFineAction;
    QAction* m_speedNormalAction;
    QAction* m_debugAction;
    QAction* m_screenshotAction;
    QAction* m_copyImageAction;
    QAction* m_copyTextAction;
    QAction* m_pasteAction;
    QAction* m_settingsAction;
    QAction* m_tapeHookAction;
    QAction* m_muteTapeAction;
    QAction* m_colorMenuAction;
    QAction* m_colorAction;
    QAction* m_colorMonoOrigAction;
    QAction* m_colorMonoAction;
    QAction* m_colorGrayscaleAction;
    QAction* m_colorColor1Action;
    QAction* m_colorColor2Action;
    QAction* m_colorColor3Action;
    QAction* m_bwAction;
    QAction* m_cropAction;
    QAction* m_aspectAction;
    QAction* m_wideScreenAction;
    QAction* m_fontAction;
    QAction* m_fullscreenAction;
    QAction* m_fullwindowAction;
    QAction* m_smoothingAction;
    QAction* m_smoothingNearestAction;
    QAction* m_smoothingBilinearAction;
    QAction* m_smoothingShaderAction;
    QAction* m_smoothingSharpAction;
    QAction* m_desaturateAction;
    QAction* m_presetAction;
    QAction* m_preset1xAction;
    QAction* m_preset2xAction;
    QAction* m_preset3xAction;
    QAction* m_preset4xAction;
    QAction* m_preset5xAction;
    QAction* m_preset15xAction;
    QAction* m_preset25xAction;
    QAction* m_presetFitAction;
    QAction* m_preset384Action;
    QAction* m_preset480Action;
    QAction* m_preset576Action;
    QAction* m_preset600Action;
    QAction* m_preset720Action;
    QAction* m_preset768Action;
    QAction* m_preset864Action;
    QAction* m_preset960Action;
    QAction* m_preset1080Action;
    QAction* m_preset576wAction;
    QAction* m_preset720wAction;
    QAction* m_preset864wAction;
    QAction* m_preset1080wAction;
    QAction* m_preserveSizeAction;
    QAction* m_platformHelpAction;
    QAction* m_aboutAction;
    QAction* m_qwertyAction;
    QAction* m_jcukenAction;
    QAction* m_smartAction;
    QAction* m_autosaveAction;
    QAction* m_muteAction;
    QAction* m_fastResetAction;
    QAction* m_printerCaptureAction;
    QAction* m_mouseCaptureAction;

    QAction* m_loadLastFilesActions[LAST_FILES_QTY];
    QAction* m_loadRunLastFilesActions[LAST_FILES_QTY];
    QAction* m_fddALastFilesActions[LAST_FILES_QTY];
    QAction* m_fddBLastFilesActions[LAST_FILES_QTY];
    QAction* m_fddCLastFilesActions[LAST_FILES_QTY];
    QAction* m_fddDLastFilesActions[LAST_FILES_QTY];
    QAction* m_hddLastFilesActions[LAST_FILES_QTY];
    QAction* m_eddLastFilesActions[LAST_FILES_QTY];
    QAction* m_edd2LastFilesActions[LAST_FILES_QTY];

    QAction* m_lastPlatformsActions[LAST_PLATFORMS_QTY];

    QShortcut* m_shiftF10shortcut;

    QMap<QPair<int, int>, QPair<QAction*, QIcon*>> m_fixedSizeActionMap;
};


// Releases the emulated mouse capture of the active window on Alt/Meta
// before the key reaches any shortcut
class MouseCaptureKeyFilter : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
};


#ifndef __APPLE__
    #define ADD_HOTKEY(keyList, key) \
    keyList.append(QKeySequence(Qt::ALT | key)); \
    keyList.append(QKeySequence(Qt::META | key))
#else
    #define ADD_HOTKEY(keyList, key) \
    keyList.append(QKeySequence(Qt::ALT | key))
#endif

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
#define SET_INI_CODEC(x) (x).setIniCodec("UTF-8")
#else
    #define SET_INI_CODEC(x)
#endif


#endif // QTMAINWINDOW_H
