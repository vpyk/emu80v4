/*
 *  Emu80 v. 4.x
 *  © Viktor Pykhonin <pyk@mail.ru>, 2019-2026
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

#include <QSettings>
#include <QFileDialog>
#include <QStringList>

#include "qtConfigWidget.h"
#include "ui_qtApogeyConfig.h"
#include "ui_qtKorvetConfig.h"
#include "ui_qtVectorConfig.h"
#include "ui_qtZxConfig.h"
#include "ui_qtSpecConfig.h"
#include "ui_qtOkeanConfig.h"
#include "ui_qtPartnerConfig.h"
#include "ui_qtOrionConfig.h"
#include "ui_qtSpMx2Config.h"

#include "../Pal.h"

#include "qtMainWindow.h" // SET_INI_CODEC

ConfigWidget::ConfigWidget(QWidget* parent) : QWidget(parent)
{
    m_settings = new QSettings();
    SET_INI_CODEC(*m_settings);
    m_baseDir.setPath(QString::fromUtf8(palGetBasePath().c_str()));
}


ConfigWidget::~ConfigWidget()
{
    delete m_settings;
}


void ConfigWidget::tune(const QString &platformGroupName)
{
    m_platformGroupName = platformGroupName;
    tune();
}


ConfigWidget* ConfigWidget::create(QString platformName)
{
    QString groupName = platformName.section('.', 0, 0);
    ConfigWidget* widget;
    if (groupName == "korvet")
        widget = new KorvetConfigWidget();
    else if (groupName == "vector")
        widget = new VectorConfigWidget();
    else if (groupName == "zx")
        widget = new ZxConfigWidget();
    else if (groupName == "spec")
        widget = new SpecConfigWidget();
    else if (groupName == "okean")
        widget = new OkeanConfigWidget();
    else if (groupName == "orion")
        widget = new OrionConfigWidget();
    else if (groupName == "spmx2")
        widget = new SpMx2ConfigWidget();
    /*else if (groupName == "partner")
        widget = new PartnerConfigWidget();*/
    else // if (groupName == "apogey" || platformName == "rk86" || platformName == "kr04" || platformName == "mikrosha" || platformName == "mikro80" || platformName == "ut88")
    widget = new ApogeyConfigWidget();

    widget->m_platformName = platformName;
    widget->m_platformGroupName = groupName;

    widget->tune();
    return widget;
}


void ConfigWidget::optBegin()
{
    m_settings->beginGroup(m_platformGroupName + "-config");
}


void ConfigWidget::optSave(QString option, QString value)
{
    m_settings->setValue(option, value);
}


QVariant ConfigWidget::optLoad(QString option)
{
    return m_settings->value(option, m_defValues[option]);
}


void ConfigWidget::optEnd()
{
    m_settings->endGroup();
}


QString ConfigWidget::selectFile(QString fileName, bool dirMode, QString title, QString filter)
{
    QStringList filters;
    filters.append(filter);
    filters.append(tr("All Files (*.*)"));
    QDir oldDir;

    if (!dirMode) {
        QFileInfo fileInfo;
        fileInfo.setFile(m_baseDir, fileName);
        oldDir = fileInfo.absoluteDir();
    } else
        oldDir.setPath(QDir(fileName).absolutePath());
    if (!oldDir.exists())
        oldDir = m_baseDir;

    QFileDialog fileDialog(this);
    fileDialog.setWindowTitle(title);
    fileDialog.setAcceptMode(QFileDialog::QFileDialog::AcceptOpen);
    fileDialog.setFileMode(dirMode ? QFileDialog::Directory : QFileDialog::ExistingFiles);
    fileDialog.setNameFilters(filters);
    fileDialog.setDirectory(oldDir);
    if (fileDialog.exec() == QDialog::Accepted) {
        fileName = fileDialog.selectedFiles().constFirst(); // Qt >= 5.6
        QString relFileName = m_baseDir.relativeFilePath(fileName);
        return relFileName.startsWith("..") ? fileName : relFileName;
    }
    return "";
}


void ConfigWidget::selectFile(QLabel* label, bool dirMode, QString title, QString filter)
{
    QString file = selectFile(label->text(), dirMode, title, filter);
    if (file != "")
        label->setText(file);
}


// ######## Apogey (& RK) config widget ########

ApogeyConfigWidget::ApogeyConfigWidget(QWidget *parent) :
    ConfigWidget(parent),
    ui(new Ui::ApogeyConfigWidget)
{
    ui->setupUi(this);

    connect(ui->romDiskToolButton, SIGNAL(clicked()), this, SLOT(onSelectRomDisk()));
    connect(ui->sdToolButton, SIGNAL(clicked()), this, SLOT(onSelectSdDir()));
    connect(ui->sdosToolButton, SIGNAL(clicked()), this, SLOT(onSelectSdImg()));
}


void ApogeyConfigWidget::tune()
{
    ui->sdEnableCheckBox->setVisible(m_platformGroupName == "kr04");
    ui->romDiskEnableCheckBox->setVisible(m_platformGroupName == "mikrosha");
    ui->sdosGroupBox->setVisible(m_platformGroupName == "rk86" || m_platformGroupName == "spec");
    ui->romDiskGroupBox->setVisible(m_platformGroupName != "kr04" && m_platformGroupName != "partner" && m_platformGroupName != "spec" && m_platformGroupName != "spmx2");
    ui->sdGroupBox->setVisible(m_platformGroupName != "mikrosha" && m_platformGroupName != "mikro80" && m_platformGroupName != "ut88");

    if (m_platformGroupName == "spec") {
        ui->hwmPvvVv55RadioButton->setEnabled(false);
        ui->n8vemRadioButton->setEnabled(false);
        ui->n8vemVv55RadioButton->setEnabled(false);
        ui->msxRadioButton->setEnabled(false);
    }
}


void ApogeyConfigWidget::loadConfig()
{
    if (m_platformGroupName == "apogey") {
        m_defValues["CFG_ROMDISK_FILE"] = "apogey/romdisk512.bin";
        m_defValues["CFG_SD_DIR"] = "apogey/sdcard";
    } else if (m_platformGroupName == "rk86") {
        m_defValues["CFG_ROMDISK_FILE"] = "rk86/romdisk.bin";
        m_defValues["CFG_SD_DIR"] = "rk86/sdcard";
        m_defValues["CFG_SD_IMG"] = "rk86/sd_rk86.img";
        m_defValues["CFG_SD_TYPE"] = "HWMPVV";
    } else if (m_platformGroupName == "kr04") {
        m_defValues["CFG_SD_DIR"] = "kr04/sdcard";
        m_defValues["CFG_EXT_STORAGE"] = "SD";
    } else if (m_platformGroupName == "mikrosha") {
        m_defValues["CFG_ROMDISK_FILE"] = "mikrosha/extrom.bin";
        m_defValues["CFG_EXT_STORAGE"] = "NONE";
    } else if (m_platformGroupName == "partner") {
        m_defValues["CFG_SD_DIR"] = "partner/sdcard";
    } else if (m_platformGroupName == "mikro80") {
        m_defValues["CFG_ROMDISK_FILE"] = "mikro80/romdisk.bin";
    } else if (m_platformGroupName == "ut88") {
        m_defValues["CFG_ROMDISK_FILE"] = "ut88/romdisk.bin";
    } else if (m_platformGroupName == "spec") {
        m_defValues["CFG_SD_DIR"] = "spec/sdcard";
        m_defValues["CFG_SD_IMG"] = "spec/sd_spec.img";
        m_defValues["CFG_SD_TYPE"] = "HWMPVV";
    } else if (m_platformGroupName == "spmx2") {
        m_defValues["CFG_SD_DIR"] = "specmx/sdcard";
    }

    optBegin();
    /*QString extStorage = optLoad("CFG_EXT_STORAGE").toString();
    ui->sdRadioButton->setChecked(extStorage == "SD");
    ui->romDiskRadioButton->setChecked(extStorage == "ROMDISK");*/
    ui->romDiskLabel->setText(optLoad("CFG_ROMDISK_FILE").toString());
    ui->sdLabel->setText(optLoad("CFG_SD_DIR").toString());
    ui->sdosLabel->setText(optLoad("CFG_SD_IMG").toString());
    ui->sdEnableCheckBox->setChecked(optLoad("CFG_EXT_STORAGE").toString() == "SD");
    ui->romDiskEnableCheckBox->setChecked(optLoad("CFG_EXT_STORAGE").toString() == "ROMDISK");

    ui->hwmPvvRadioButton->setChecked(optLoad("CFG_SD_TYPE").toString() == "HWMPVV");
    ui->hwmPvvVv55RadioButton->setChecked(optLoad("CFG_SD_TYPE").toString() == "HWMPVV_VV55");
    ui->n8vemRadioButton->setChecked(optLoad("CFG_SD_TYPE").toString() == "N8VEM");
    ui->n8vemVv55RadioButton->setChecked(optLoad("CFG_SD_TYPE").toString() == "N8VEM_VV55");
    ui->msxRadioButton->setChecked(optLoad("CFG_SD_TYPE").toString() == "MSX");
    optEnd();
}

void ApogeyConfigWidget::saveConfig()
{
    optBegin();
    //QString extStorage = ui->sdRadioButton->isChecked() ? "SD" : "ROMDISK";
    //optSave("CFG_EXT_STORAGE", extStorage);
    if (m_platformGroupName == "mikrosha") {
        optSave("CFG_EXT_STORAGE", ui->romDiskEnableCheckBox->isChecked() ? "ROMDISK" : "NONE");
        optSave("CFG_ROMDISK_FILE", ui->romDiskLabel->text());
    } else if (m_platformGroupName == "kr04") {
        optSave("CFG_EXT_STORAGE", ui->sdEnableCheckBox->isChecked() ? "SD" : "NONE");
        optSave("CFG_SD_DIR", ui->sdLabel->text());
    } else if (m_platformGroupName == "partner") {
        optSave("CFG_SD_DIR", ui->sdLabel->text());
    } else if (m_platformGroupName == "mikro80") {
        optSave("CFG_ROMDISK_FILE", ui->romDiskLabel->text());
    } else {
        optSave("CFG_ROMDISK_FILE", ui->romDiskLabel->text());
        optSave("CFG_SD_DIR", ui->sdLabel->text());
        if (m_platformGroupName != "apogey") {
            optSave("CFG_SD_IMG", ui->sdosLabel->text());
            QString sdType;
            if (ui->hwmPvvVv55RadioButton->isChecked())
                sdType = "HWMPVV_VV55";
            else if (ui->n8vemRadioButton->isChecked())
                sdType = "N8VEM";
            else if (ui->n8vemVv55RadioButton->isChecked())
                sdType = "N8VEM_VV55";
            else if (ui->msxRadioButton->isChecked())
                sdType = "MSX";
            else //if (ui->hwmPvvRadioButton->isChecked())
                sdType = "HWMPVV";
            optSave("CFG_SD_TYPE", sdType);
        }
    }
    optEnd();
}

void ApogeyConfigWidget::setDefaults()
{
    //ui->romDiskRadioButton->setChecked(true);
    ui->romDiskLabel->setText(m_defValues["CFG_ROMDISK_FILE"]);
    ui->sdLabel->setText(m_defValues["CFG_SD_DIR"]);
    ui->sdosLabel->setText(m_defValues["CFG_SD_IMG"]);
    ui->sdEnableCheckBox->setChecked(m_defValues["CFG_EXT_STORAGE"] == "SD");
    ui->romDiskEnableCheckBox->setChecked(m_defValues["CFG_EXT_STORAGE"] == "ROMDISK");
    ui->hwmPvvRadioButton->setChecked(m_defValues["CFG_SD_TYPE"] == "HWMPVV");
}


void ApogeyConfigWidget::onSelectRomDisk()
{
    selectFile(ui->romDiskLabel, false, tr("Select ROM Disk File"), tr("ROM Disk Files") + " (*.bin *.rom)");
}


void ApogeyConfigWidget::onSelectSdDir()
{
    selectFile(ui->sdLabel, true, tr("Select SD Card Folder"));
}


void ApogeyConfigWidget::onSelectSdImg()
{
    selectFile(ui->sdosLabel, false, tr("Select SD Card Image File"));
}


// ######## Korvet config widget ########

KorvetConfigWidget::KorvetConfigWidget(QWidget *parent) :
    ConfigWidget(parent),
    ui(new Ui::KorvetConfigWidget)
{
    ui->setupUi(this);
}


void KorvetConfigWidget::loadConfig()
{
    m_defValues["CFG_PPI3"] = "AY";
    m_defValues["CFG_OPTS"] = "2";
    m_defValues["CFG_MOUSE"] = "OFF";

    optBegin();
    ui->psgCheckBox->setChecked(optLoad("CFG_PPI3").toString() == "AY");
    ui->mouseCheckBox->setChecked(optLoad("CFG_MOUSE").toString() == "ON");
    QString val = optLoad("CFG_OPTS").toString();
    optEnd();

    if (val == "1") {
        ui->opts1RadioButton->setChecked(val == "1");
        ui->opts1RadioButton->setFocus();
    } else if (val == "2") {
        ui->opts2RadioButton->setChecked(true);
        ui->opts2RadioButton->setFocus();
    }
}

void KorvetConfigWidget::saveConfig()
{
    optBegin();
    optSave("CFG_PPI3", ui->psgCheckBox->isChecked() ? "AY" : "NONE");
    optSave("CFG_OPTS", ui->opts1RadioButton->isChecked() ? "1" : "2");
    optSave("CFG_MOUSE", ui->mouseCheckBox->isChecked() ? "ON" : "OFF");
    optEnd();
}

void KorvetConfigWidget::setDefaults()
{
    ui->psgCheckBox->setChecked(m_defValues["CFG_PPI3"] == "AY");
    ui->opts1RadioButton->setChecked(m_defValues["CFG_OPTS"] == "1");
    ui->opts2RadioButton->setChecked(m_defValues["CFG_OPTS"] == "2");
    ui->mouseCheckBox->setChecked(m_defValues["CFG_MOUSE"] == "ON");
}


// ######## Vector config widget ########

VectorConfigWidget::VectorConfigWidget(QWidget *parent) :
    ConfigWidget(parent),
    ui(new Ui::VectorConfigWidget)
{
    ui->setupUi(this);
}


void VectorConfigWidget::loadConfig()
{
    m_defValues["CFG_EDD"] = "EDD";
    m_defValues["CFG_TS"] = "OFF";
    m_defValues["CFG_MOUSE"] = "OFF";

    optBegin();
    ui->tsCheckBox->setChecked(optLoad("CFG_TS").toString() == "ON");
    ui->mouseCheckBox->setChecked(optLoad("CFG_MOUSE").toString() == "ON");
    QString val = optLoad("CFG_EDD").toString();
    optEnd();

    if (val == "NONE")
        ui->noneRadioButton->setChecked(true);
    else if (val == "EDD")
        ui->edd1RadioButton->setChecked(true);
    else if (val == "EDDx2")
        ui->edd2RadioButton->setChecked(true);
    else if (val == "ERAM")
        ui->eramRadioButton->setChecked(true);
}

void VectorConfigWidget::saveConfig()
{
    QString val;
    if (ui->noneRadioButton->isChecked())
        val = "NONE";
    else if (ui->edd1RadioButton->isChecked())
        val = "EDD";
    else if (ui->edd2RadioButton->isChecked())
        val = "EDDx2";
    else if (ui->eramRadioButton->isChecked())
        val = "ERAM";

    optBegin();
    optSave("CFG_EDD", val);
    optSave("CFG_TS", ui->tsCheckBox->isChecked() ? "ON" : "OFF");
    optSave("CFG_MOUSE", ui->mouseCheckBox->isChecked() ? "ON" : "OFF");
    optEnd();
}


void VectorConfigWidget::setDefaults()
{
    ui->edd1RadioButton->setChecked(m_defValues["CFG_EDD"] == "EDD");
    ui->tsCheckBox->setChecked(m_defValues["CFG_TS"] == "ON");
    ui->mouseCheckBox->setChecked(m_defValues["CFG_MOUSE"] == "ON");
}


// ######## Zx config widget ########

ZxConfigWidget::ZxConfigWidget(QWidget *parent) :
    ConfigWidget(parent),
    ui(new Ui::ZxConfigWidget)
{
    ui->setupUi(this);
}


void ZxConfigWidget::loadConfig()
{
    m_defValues["CFG_AY_48K"] = "OFF";
    m_defValues["CFG_AY_TS"] = "ON";
    m_defValues["CFG_GS"] = "OFF";
    m_defValues["CFG_BDI_48_128"] = "OFF";
    m_defValues["CFG_CONTENTION"] = "ON";
    m_defValues["CFG_MOUSE"] = "OFF";
    m_defValues["CFG_MOUSE_WHEEL"] = "OFF";

    optBegin();

    ui->ay48kCheckBox->setChecked(optLoad("CFG_AY_48K").toString() == "ON");
    ui->tsCheckBox->setChecked(optLoad("CFG_AY_TS").toString() == "ON");
    ui->gsCheckBox->setChecked(optLoad("CFG_GS").toString() == "ON");
    ui->bdiCheckBox->setChecked(optLoad("CFG_BDI_48_128").toString() == "ON");
    ui->contentionCheckBox->setChecked(optLoad("CFG_CONTENTION").toString() == "ON");
    ui->mouseCheckBox->setChecked(optLoad("CFG_MOUSE").toString() == "ON");
    ui->mouseWheelCheckBox->setChecked(optLoad("CFG_MOUSE_WHEEL").toString() == "ON");

    optEnd();
}

void ZxConfigWidget::saveConfig()
{
    optBegin();

    optSave("CFG_AY_48K", ui->ay48kCheckBox->isChecked() ? "ON" : "OFF");
    optSave("CFG_AY_TS", ui->tsCheckBox->isChecked() ? "ON" : "OFF");
    optSave("CFG_GS", ui->gsCheckBox->isChecked() ? "ON" : "OFF");
    optSave("CFG_BDI_48_128", ui->bdiCheckBox->isChecked() ? "ON" : "OFF");
    optSave("CFG_CONTENTION", ui->contentionCheckBox->isChecked() ? "ON" : "OFF");
    optSave("CFG_MOUSE", ui->mouseCheckBox->isChecked() ? "ON" : "OFF");
    optSave("CFG_MOUSE_WHEEL", ui->mouseWheelCheckBox->isChecked() ? "ON" : "OFF");

    optEnd();
}

void ZxConfigWidget::setDefaults()
{
    ui->ay48kCheckBox->setChecked(m_defValues["CFG_AY_48K"] == "ON");
    ui->tsCheckBox->setChecked(m_defValues["CFG_AY_TS"] == "ON");
    ui->gsCheckBox->setChecked(m_defValues["CFG_GS"] == "ON");
    ui->bdiCheckBox->setChecked(m_defValues["CFG_BDI_48_128"] == "ON");
    ui->contentionCheckBox->setChecked(m_defValues["CFG_CONTENTION"] == "ON");
    ui->mouseCheckBox->setChecked(m_defValues["CFG_MOUSE"] == "ON");
    ui->mouseWheelCheckBox->setChecked(m_defValues["CFG_MOUSE_WHEEL"] == "ON");
}


// ######## Specialist config widget ########

SpecConfigWidget::SpecConfigWidget(QWidget *parent) :
    ConfigWidget(parent),
    ui(new Ui::SpecConfigWidget)
{
    ui->setupUi(this);
}


void SpecConfigWidget::loadConfig()
{
    m_defValues["CFG_INTS"] = "OFF";
    m_defValues["CFG_MOUSE"] = "OFF";
    m_defValues["CFG_AY"] = "NONE";

    optBegin();

    ui->intsCheckBox->setChecked(optLoad("CFG_INTS").toString() == "ON");
    ui->mouseCheckBox->setChecked(optLoad("CFG_MOUSE").toString() == "ON");
    QString val = optLoad("CFG_AY").toString();
    if (val == "NONE")
        ui->noneRadioButton->setChecked(true);
    else if (val == "AY")
        ui->ayRadioButton->setChecked(true);
    else if (val == "TS")
        ui->tsRadioButton->setChecked(true);

    optEnd();
}

void SpecConfigWidget::saveConfig()
{
    optBegin();

    optSave("CFG_INTS", ui->intsCheckBox->isChecked() ? "ON" : "OFF");
    optSave("CFG_MOUSE", ui->mouseCheckBox->isChecked() ? "ON" : "OFF");
    QString val;
    if (ui->noneRadioButton->isChecked())
        val = "NONE";
    else if (ui->ayRadioButton->isChecked())
        val = "AY";
    else if (ui->tsRadioButton->isChecked())
        val = "TS";

    optSave("CFG_AY", val);

    optEnd();
}

void SpecConfigWidget::setDefaults()
{
    ui->noneRadioButton->setChecked(m_defValues["CFG_AY"] == "NONE");
    ui->ayRadioButton->setChecked(m_defValues["CFG_AY"] == "AY");
    ui->tsRadioButton->setChecked(m_defValues["CFG_TS"] == "TS");
    ui->intsCheckBox->setChecked(m_defValues["CFG_INTS"] == "ON");
    ui->mouseCheckBox->setChecked(m_defValues["CFG_MOUSE"] == "ON");
}


// ######## Okean config widget ########

OkeanConfigWidget::OkeanConfigWidget(QWidget *parent) :
    ConfigWidget(parent),
    ui(new Ui::OkeanConfigWidget)
{
    ui->setupUi(this);
}


void OkeanConfigWidget::loadConfig()
{
    m_defValues["CFG_BIOS_VER"] = "6";

    optBegin();

    QString val = optLoad("CFG_BIOS_VER").toString();
    if (val == "4") {
        ui->rel4RadioButton->setChecked(true);
        ui->rel4RadioButton->setFocus();
    } else if (val == "5") {
        ui->rel5RadioButton->setChecked(true);
        ui->rel5RadioButton->setFocus();
    } else if (val == "6") {
        ui->rel6RadioButton->setChecked(true);
        ui->rel6RadioButton->setFocus();
    } else if (val == "7") {
        ui->rel7RadioButton->setChecked(true);
        ui->rel7RadioButton->setFocus();
    } else if (val == "7m") {
        ui->rel7mRadioButton->setChecked(true);
        ui->rel7mRadioButton->setFocus();
    } else if (val == "8") {
        ui->rel8RadioButton->setChecked(true);
        ui->rel8RadioButton->setFocus();
    } else if (val == "8p") {
        ui->rel8pRadioButton->setChecked(true);
        ui->rel8pRadioButton->setFocus();
    }

    optEnd();
}

void OkeanConfigWidget::saveConfig()
{
    optBegin();

    QString val;
    if (ui->rel4RadioButton->isChecked())
        val = "4";
    else if (ui->rel5RadioButton->isChecked())
        val = "5";
    else if (ui->rel6RadioButton->isChecked())
        val = "6";
    else if (ui->rel7RadioButton->isChecked())
        val = "7";
    else if (ui->rel7mRadioButton->isChecked())
        val = "7m";
    else if (ui->rel8RadioButton->isChecked())
        val = "8";
    else if (ui->rel8pRadioButton->isChecked())
        val = "8p";

    optSave("CFG_BIOS_VER", val);

    optEnd();
}

void OkeanConfigWidget::setDefaults()
{
    ui->rel4RadioButton->setChecked(m_defValues["CFG_BIOS_VER"] == "4");
    ui->rel5RadioButton->setChecked(m_defValues["CFG_BIOS_VER"] == "5");
    ui->rel6RadioButton->setChecked(m_defValues["CFG_BIOS_VER"] == "6");
    ui->rel7RadioButton->setChecked(m_defValues["CFG_BIOS_VER"] == "7");
    ui->rel7mRadioButton->setChecked(m_defValues["CFG_BIOS_VER"] == "7m");
    ui->rel8RadioButton->setChecked(m_defValues["CFG_BIOS_VER"] == "8");
    ui->rel8pRadioButton->setChecked(m_defValues["CFG_BIOS_VER"] == "8p");
}


// ######## Partner config widget ########

PartnerConfigWidget::PartnerConfigWidget(QWidget *parent) :
    ConfigWidget(parent),
    ui(new Ui::PartnerConfigWidget)
{
    ui->setupUi(this);
}


void PartnerConfigWidget::loadConfig()
{
    m_defValues["CFG_ROMSET_VER"] = "3";

    optBegin();

    QString val = optLoad("CFG_ROMSET_VER").toString();
    if (val == "3") {
        ui->v3RadioButton->setChecked(true);
        ui->v3RadioButton->setFocus();
    } else if (val == "2") {
        ui->v2RadioButton->setChecked(true);
        ui->v2RadioButton->setFocus();
    } else if (val == "1") {
        ui->v1RadioButton->setChecked(true);
        ui->v1RadioButton->setFocus();
    } else if (val == "1.03") {
        ui->v103RadioButton->setChecked(true);
        ui->v103RadioButton->setFocus();
    }

    optEnd();
}

void PartnerConfigWidget::saveConfig()
{
    optBegin();

    QString val;
    if (ui->v3RadioButton->isChecked())
        val = "3";
    else if (ui->v2RadioButton->isChecked())
        val = "2";
    else if (ui->v1RadioButton->isChecked())
        val = "1";
    else if (ui->v103RadioButton->isChecked())
        val = "1.03";

    optSave("CFG_ROMSET_VER", val);

    optEnd();
}

void PartnerConfigWidget::setDefaults()
{
    ui->v3RadioButton->setChecked(m_defValues["CFG_ROMSET_VER"] == "3");
    ui->v2RadioButton->setChecked(m_defValues["CFG_ROMSET_VER"] == "2");
    ui->v1RadioButton->setChecked(m_defValues["CFG_ROMSET_VER"] == "1");
    ui->v103RadioButton->setChecked(m_defValues["CFG_ROMSET_VER"] == "1.03");
}


// ######## Orion config widget ########

OrionConfigWidget::OrionConfigWidget(QWidget *parent) :
    ConfigWidget(parent),
    ui(new Ui::OrionConfigWidget)
{
    ui->setupUi(this);
}


void OrionConfigWidget::loadConfig()
{
    m_defValues["CFG_Z80CARD2_AY"] = "ON";
    m_defValues["CFG_Z80CARD2_480PX"] = "ON";
    m_defValues["CFG_MOUSE"] = "OFF";

    optBegin();
    ui->ayCheckBox->setChecked(optLoad("CFG_Z80CARD2_AY").toString() == "ON");
    ui->enable480CheckBox->setChecked(optLoad("CFG_Z80CARD2_480PX").toString() == "ON");
    ui->mouseCheckBox->setChecked(optLoad("CFG_MOUSE").toString() == "ON");
    optEnd();
}

void OrionConfigWidget::saveConfig()
{
    optBegin();
    optSave("CFG_Z80CARD2_AY", ui->ayCheckBox->isChecked() ? "ON" : "OFF");
    optSave("CFG_Z80CARD2_480PX", ui->enable480CheckBox->isChecked() ? "ON" : "OFF");
    optSave("CFG_MOUSE", ui->mouseCheckBox->isChecked() ? "ON" : "OFF");
    optEnd();
}

void OrionConfigWidget::setDefaults()
{
    ui->ayCheckBox->setChecked(m_defValues["CFG_Z80CARD2_AY"] == "ON");
    ui->enable480CheckBox->setChecked(m_defValues["CFG_Z80CARD2_480PX"] == "ON");
    ui->mouseCheckBox->setChecked(m_defValues["CFG_MOUSE"] == "ON");
}


void OrionConfigWidget::tune()
{
    ui->Z80Card2GroupBox->setVisible(m_platformName == "orion.z2");
}


// ######## SpMx2 config widget ########

SpMx2ConfigWidget::SpMx2ConfigWidget(QWidget *parent) :
    ConfigWidget(parent),
    ui(new Ui::SpMx2ConfigWidget)
{
    ui->setupUi(this);
}


void SpMx2ConfigWidget::loadConfig()
{
    m_defValues["CFG_DISABLE_5COLOR"] = "OFF";
    m_defValues["CFG_MOUSE"] = "OFF";

    optBegin();
    ui->disable5colorCheckBox->setChecked(optLoad("CFG_DISABLE_5COLOR").toString() == "ON");
    ui->mouseCheckBox->setChecked(optLoad("CFG_MOUSE").toString() == "ON");
    optEnd();
}

void SpMx2ConfigWidget::saveConfig()
{
    optBegin();
    optSave("CFG_DISABLE_5COLOR", ui->disable5colorCheckBox->isChecked() ? "ON" : "OFF");
    optSave("CFG_MOUSE", ui->mouseCheckBox->isChecked() ? "ON" : "OFF");
    optEnd();
}

void SpMx2ConfigWidget::setDefaults()
{
    ui->disable5colorCheckBox->setChecked(m_defValues["CFG_DISABLE_5COLOR"] == "ON");
    ui->mouseCheckBox->setChecked(m_defValues["CFG_MOUSE"] == "ON");
}
