#include "ConfigurationPanel.h"

#include <algorithm>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

ConfigurationPanel::ConfigurationPanel(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(8);
    layout->setContentsMargins(12, 12, 12, 12);

    auto *lblTitle = new QLabel("Settings", this);
    lblTitle->setStyleSheet("font-size: 18px; font-weight: bold;");
    layout->addWidget(lblTitle);

    layout->addWidget(new QLabel("Notification Sound:", this));
    comboSound_ = new QComboBox(this);
    QStringList soundItems{"Silent", "Custom Audio File", AppSettings::randomSoundName()};
    soundItems << AppSettings::builtInSoundNames();
    comboSound_->addItems(soundItems);
    layout->addWidget(comboSound_);

    auto *fileLayout = new QHBoxLayout();
    txtSoundFile_ = new QLineEdit(this);
    txtSoundFile_->setPlaceholderText("Path to WAV / MP3 / OGG / FLAC");
    btnBrowseSound_ = new QPushButton("Browse", this);
    fileLayout->addWidget(txtSoundFile_);
    fileLayout->addWidget(btnBrowseSound_);
    layout->addLayout(fileLayout);

    connect(comboSound_, &QComboBox::currentTextChanged, this, [this](const QString &soundType)
            {
        updateSoundControlsState();
        if (soundType != "Silent" && soundType != "Custom Audio File")
        {
            emit soundPreviewRequested(soundType);
        }
        else if (soundType == "Custom Audio File" && !txtSoundFile_->text().isEmpty())
        {
            emit soundPreviewRequested(txtSoundFile_->text());
        } });

    connect(btnBrowseSound_, &QPushButton::clicked, this, &ConfigurationPanel::browseForSound);

    auto *repeatLayout = new QHBoxLayout();
    chkRepeatSound_ = new QCheckBox("Repeat sound if not acknowledged", this);
    repeatLayout->addWidget(chkRepeatSound_);
    repeatLayout->addStretch();
    layout->addLayout(repeatLayout);

    auto *repeatTimingLayout = new QHBoxLayout();
    repeatTimingLayout->addWidget(new QLabel("Repeat every:", this));
    spinRepeatMinutes_ = new QSpinBox(this);
    spinRepeatMinutes_->setRange(1, AppSettings::maxRepeatMinutes);
    spinRepeatMinutes_->setValue(5);
    spinRepeatMinutes_->setSuffix(" min");
    spinRepeatMinutes_->setToolTip("Minutes to wait before repeating the alert sound.");
    repeatTimingLayout->addWidget(spinRepeatMinutes_);
    repeatTimingLayout->addSpacing(8);
    repeatTimingLayout->addWidget(new QLabel("Stop after:", this));
    spinRepeatMaxMinutes_ = new QSpinBox(this);
    spinRepeatMaxMinutes_->setRange(spinRepeatMinutes_->value(), AppSettings::maxRepeatMinutes);
    spinRepeatMaxMinutes_->setValue(AppSettings::defaultRepeatMaxMinutes);
    spinRepeatMaxMinutes_->setSuffix(" min");
    spinRepeatMaxMinutes_->setToolTip("Stop repeating and dismiss the alert after this many minutes.");
    repeatTimingLayout->addWidget(spinRepeatMaxMinutes_);
    repeatTimingLayout->addStretch();
    layout->addLayout(repeatTimingLayout);

    connect(spinRepeatMinutes_, qOverload<int>(&QSpinBox::valueChanged), this, [this](int minutes)
            {
        if (spinRepeatMaxMinutes_)
        {
            spinRepeatMaxMinutes_->setMinimum(minutes);
            if (spinRepeatMaxMinutes_->value() < minutes)
            {
                spinRepeatMaxMinutes_->setValue(minutes);
            }
        } });
    connect(chkRepeatSound_, &QCheckBox::toggled, this, [this](bool) { updateRepeatSoundControlsState(); });
    updateSoundControlsState();
    updateRepeatSoundControlsState();

    layout->addSpacing(10);
    layout->addWidget(new QLabel("Visual Notifications:", this));
    chkFlash_ = new QCheckBox("Flash screen/window on alert", this);
    chkFlash_->setChecked(true);
    layout->addWidget(chkFlash_);
    layout->addWidget(new QLabel("Flash color:", this));
    comboFlashColor_ = new QComboBox(this);
    comboFlashColor_->addItems({"Yellow", "Red", "Orange", "White", "Lime", "Cyan", "Magenta"});
    layout->addWidget(comboFlashColor_);
    connect(chkFlash_, &QCheckBox::toggled, this, [this](bool) { updateFlashColorControlsState(); });
    updateFlashColorControlsState();
    layout->addWidget(new QLabel("Alert message:", this));
    txtAlertMessage_ = new QLineEdit(this);
    txtAlertMessage_->setPlaceholderText("Time to stand up! (Click anywhere to dismiss)");
    layout->addWidget(txtAlertMessage_);

    layout->addSpacing(10);
    layout->addWidget(new QLabel("Color Theme:", this));
    comboTheme_ = new QComboBox(this);
    comboTheme_->addItems(AppSettings::themeNames());
    comboTheme_->addItem(AppSettings::randomThemeName());
    layout->addWidget(comboTheme_);

    connect(comboTheme_, &QComboBox::currentTextChanged, this, &ConfigurationPanel::themePreviewRequested);

    layout->addStretch();

    auto *buttonLayout = new QHBoxLayout();
    btnSave_ = new QPushButton("Save", this);
    btnApply_ = new QPushButton("Apply", this);
    btnCancel_ = new QPushButton("Cancel", this);

    buttonLayout->addWidget(btnSave_);
    buttonLayout->addWidget(btnApply_);
    buttonLayout->addWidget(btnCancel_);
    layout->addLayout(buttonLayout);

    btnSave_->setToolTip("Save: saves and applies the changes.");
    btnApply_->setToolTip("Apply: applies the changes without saving.");
    btnCancel_->setToolTip("Cancel: discards any changes made in this panel.");
    btnBrowseSound_->setToolTip("Browse for a custom audio file to use as the notification sound.");
    // btnSave_->installEventFilter(this);
    // btnApply_->installEventFilter(this);
    // btnCancel_->installEventFilter(this);
    // btnBrowseSound_->installEventFilter(this);

    connect(btnSave_, &QPushButton::clicked, this, &ConfigurationPanel::saveRequested);
    connect(btnApply_, &QPushButton::clicked, this, &ConfigurationPanel::applyRequested);
    connect(btnCancel_, &QPushButton::clicked, this, &ConfigurationPanel::cancelRequested);
}

bool ConfigurationPanel::eventFilter(QObject *watched, QEvent *event)
{
    const bool hoverEnter = event->type() == QEvent::Enter || event->type() == QEvent::HoverEnter;
    const bool hoverLeave = event->type() == QEvent::Leave || event->type() == QEvent::HoverLeave;
    /*
        if (hoverEnter && watched == btnSave_)
        {
            lblButtonHint_->setText("Save: saves and applies the changes.");
        }
        else if (hoverEnter && watched == btnApply_)
        {
            lblButtonHint_->setText("Apply: applies the changes without saving.");
        }
        else if (hoverLeave && (watched == btnSave_ || watched == btnApply_))
        {
            lblButtonHint_->setText("Hover over Save or Apply for details.");
        }
    */
    return QWidget::eventFilter(watched, event);
}

AppSettings ConfigurationPanel::settings() const
{
    AppSettings settings;
    settings.soundType = comboSound_->currentText();
    settings.customSoundPath = txtSoundFile_->text();
    settings.repeatSound = chkRepeatSound_ && chkRepeatSound_->isChecked();
    settings.repeatSoundMinutes = spinRepeatMinutes_ ? spinRepeatMinutes_->value() : 5;
    settings.repeatSoundMaxMinutes = spinRepeatMaxMinutes_ ? spinRepeatMaxMinutes_->value() : AppSettings::defaultRepeatMaxMinutes;
    settings.flashScreen = chkFlash_->isChecked();
    settings.flashColor = comboFlashColor_ ? comboFlashColor_->currentText().toLower() : QString("yellow");
    settings.alertMessage = txtAlertMessage_ ? txtAlertMessage_->text() : QString("Time to stand up! (Click anywhere to dismiss)");
    settings.theme = comboTheme_->currentText();
    return settings;
}

void ConfigurationPanel::applySettings(const AppSettings &settings)
{
    const QSignalBlocker themeBlocker(comboTheme_);
    const QSignalBlocker soundBlocker(comboSound_);
    QString soundType = settings.soundType;
    if (soundType.compare("Default Beep", Qt::CaseInsensitive) == 0)
    {
        soundType = "High Beep";
    }
    for (int i = 0; i < comboSound_->count(); ++i)
    {
        if (comboSound_->itemText(i).compare(soundType, Qt::CaseInsensitive) == 0)
        {
            soundType = comboSound_->itemText(i);
            break;
        }
    }
    comboSound_->setCurrentText(soundType);
    txtSoundFile_->setText(settings.customSoundPath);
    if (chkRepeatSound_)
    {
        chkRepeatSound_->setChecked(settings.repeatSound);
    }
    if (spinRepeatMinutes_)
    {
        spinRepeatMinutes_->setValue(std::clamp(settings.repeatSoundMinutes, 1, AppSettings::maxRepeatMinutes));
    }
    if (spinRepeatMaxMinutes_)
    {
        spinRepeatMaxMinutes_->setMinimum(spinRepeatMinutes_ ? spinRepeatMinutes_->value() : 1);
        spinRepeatMaxMinutes_->setValue(std::clamp(settings.repeatSoundMaxMinutes, 1, AppSettings::maxRepeatMinutes));
    }
    chkFlash_->setChecked(settings.flashScreen);
    if (comboFlashColor_)
    {
        QString fc = settings.flashColor.isEmpty() ? "yellow" : settings.flashColor.toLower();
        for (int i = 0; i < comboFlashColor_->count(); ++i)
        {
            if (comboFlashColor_->itemText(i).compare(fc, Qt::CaseInsensitive) == 0)
            {
                comboFlashColor_->setCurrentIndex(i);
                break;
            }
        }
    }
    if (txtAlertMessage_)
    {
        txtAlertMessage_->setText(settings.alertMessage.isEmpty() ? "Time to stand up! (Click anywhere to dismiss)" : settings.alertMessage);
    }
    comboTheme_->setCurrentText(settings.theme);
    updateSoundControlsState();
    updateRepeatSoundControlsState();
    updateFlashColorControlsState();
}

void ConfigurationPanel::updateSoundControlsState()
{
    const bool isCustom = (comboSound_->currentText() == "Custom Audio File");
    txtSoundFile_->setEnabled(isCustom);
    // Browse stays available so a built-in sound can be replaced by a music file.
    btnBrowseSound_->setEnabled(true);
    updateRepeatSoundControlsState();
}

void ConfigurationPanel::updateRepeatSoundControlsState()
{
    const bool soundEnabled = comboSound_ && (comboSound_->currentText() != "Silent");
    if (chkRepeatSound_)
    {
        chkRepeatSound_->setEnabled(soundEnabled);
    }
    const bool repeatActive = soundEnabled && chkRepeatSound_ && chkRepeatSound_->isChecked();
    if (spinRepeatMinutes_)
    {
        spinRepeatMinutes_->setEnabled(repeatActive);
    }
    if (spinRepeatMaxMinutes_)
    {
        spinRepeatMaxMinutes_->setEnabled(repeatActive);
    }
}

void ConfigurationPanel::updateFlashColorControlsState()
{
    if (comboFlashColor_)
        comboFlashColor_->setEnabled(chkFlash_ && chkFlash_->isChecked());
}

void ConfigurationPanel::browseForSound()
{
    // Browsing switches the notification sound to a custom file. Keep the old
    // selection so it can be restored if the user cancels the dialog.
    const QString previousSoundType = comboSound_->currentText();
    if (previousSoundType != "Custom Audio File")
    {
        const QSignalBlocker soundBlocker(comboSound_);
        comboSound_->setCurrentText("Custom Audio File");
        updateSoundControlsState();
    }

    // If a sound file is already configured, start the dialog in its folder
    // when that folder still exists.
    QString initialDir;
    const QString currentPath = txtSoundFile_->text().trimmed();
    if (!currentPath.isEmpty())
    {
        const QFileInfo currentFile(currentPath);
        if (currentFile.isDir() && currentFile.exists())
        {
            initialDir = currentFile.absoluteFilePath();
        }
        else
        {
            const QString dirPath = currentFile.absolutePath();
            if (QDir(dirPath).exists())
            {
                initialDir = dirPath;
            }
        }
    }

    const QString fileName = QFileDialog::getOpenFileName(
        this, "Open Audio File", initialDir,
        "Audio Files (*.wav *.mp3 *.ogg *.flac);;All Files (*)");
    if (!fileName.isEmpty())
    {
        txtSoundFile_->setText(fileName);
        emit soundPreviewRequested(fileName);
    }
    else if (previousSoundType != "Custom Audio File")
    {
        const QSignalBlocker soundBlocker(comboSound_);
        comboSound_->setCurrentText(previousSoundType);
        updateSoundControlsState();
    }
}
