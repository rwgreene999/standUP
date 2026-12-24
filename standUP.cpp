#include "standUP.h"

#include <algorithm>
#include <QApplication>
#include <QDateTime>
#include <QEvent>
#include <QMessageBox>
#include <QRandomGenerator>
#include <QStackedWidget>
#include <QTimer>
#include <QTime>

#include "AudioPlayer.h"
#include "ConfigurationPanel.h"
#include "MainScreen.h"
#include "StopwatchWindow.h"
#include "SystemAlert.h"

standUP::standUP(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(QString("standUP v%1").arg(APP_VERSION));
    resize(360, 360);

    qApp->installEventFilter(this);

    stackedWidget_ = new QStackedWidget(this);

    mainScreen_ = new MainScreen(this);
    configPanel_ = new ConfigurationPanel(this);

    stackedWidget_->addWidget(mainScreen_);
    stackedWidget_->addWidget(configPanel_);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(stackedWidget_);
    setLayout(layout);

    clockTimer_ = new QTimer(this);
    connect(clockTimer_, &QTimer::timeout, this, &standUP::updateClock);
    clockTimer_->start(1000);

    countdownTimer_ = new QTimer(this);
    connect(countdownTimer_, &QTimer::timeout, this, &standUP::updateClock);

    audioPlayer_ = new AudioPlayer(this);
    systemAlert_ = new SystemAlert(this, this);

    connect(audioPlayer_, &AudioPlayer::alertRepeatLimitReached, this, [this]()
            {
        if (!isAlerting_)
        {
            return;
        }
        dismissAlert();
        mainScreen_->statusLabel()->setText("Status: Idle (alert timed out)"); });

    connect(mainScreen_, &MainScreen::applyInputRequested, this, &standUP::onApplyInputTime);
    connect(mainScreen_, &MainScreen::goStopRequested, this, &standUP::onToggleGoStop);
    connect(mainScreen_, &MainScreen::pauseResumeRequested, this, &standUP::onTogglePauseResume);
    connect(mainScreen_, &MainScreen::settingsRequested, this, &standUP::showSettings);
    connect(mainScreen_, &MainScreen::addMinutesRequested, this, &standUP::onAddMinutes);
    connect(mainScreen_, &MainScreen::stopwatchRequested, this, &standUP::onOpenStopwatch);
    connect(mainScreen_, &MainScreen::beginStopwatchRequested, this, &standUP::onBeginStopwatch);
    connect(configPanel_, &ConfigurationPanel::saveRequested, this, &standUP::saveSettings);
    connect(configPanel_, &ConfigurationPanel::applyRequested, this, &standUP::applySettings);
    connect(configPanel_, &ConfigurationPanel::cancelRequested, this, &standUP::cancelSettings);
    connect(configPanel_, &ConfigurationPanel::themePreviewRequested, this, &standUP::onThemePreview);
    connect(configPanel_, &ConfigurationPanel::soundPreviewRequested, this, [this](const QString &filePath)
            { audioPlayer_->playPreview(filePath); });

    settings_.load();
    sessionTheme_ = (settings_.theme == AppSettings::randomThemeName()) ? pickRandomTheme() : settings_.theme;
    configPanel_->applySettings(settings_);

    audioPlayer_->configure(settings_);
    systemAlert_->configure(settings_, normalStyleSheet_);
    applyTheme();
    updateClock();
}

standUP::~standUP()
{
    if (stopwatchWindow_)
    {
        stopwatchWindow_->close();
        delete stopwatchWindow_;
        stopwatchWindow_ = nullptr;
    }
}

bool standUP::eventFilter(QObject *watched, QEvent *event)
{
    if (isAlerting_)
    {
        // The alert tries not to steal focus, but some window managers may
        // still activate it. Swallow keys for the first 3 seconds to avoid
        // typing into standUP when the user was typing in another app.
        if ((event->type() == QEvent::KeyPress ||
             event->type() == QEvent::KeyRelease ||
             event->type() == QEvent::ShortcutOverride) &&
            alertKeyIgnoreTimer_.isValid() &&
            alertKeyIgnoreTimer_.elapsed() < 3000)
        {
            return true;
        }

        if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::TouchBegin)
        {
            auto *widget = qobject_cast<QWidget *>(watched);
            if (widget && (widget == this || this->isAncestorOf(widget)))
            {
                dismissAlert();
                return true;
            }
        }
    }
    else if (audioPlayer_ && audioPlayer_->isPlaying())
    {
        if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::TouchBegin)
        {
            auto *widget = qobject_cast<QWidget *>(watched);
            if (widget && (widget == this || this->isAncestorOf(widget)))
            {
                audioPlayer_->stopPlayback();
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

void standUP::updateClock()
{
    QDateTime now = QDateTime::currentDateTime();
    mainScreen_->currentTimeLabel()->setText("Current Time: " + now.toString("HH:mm:ss"));

    if (isRunning_ && !isPaused_)
    {
        qint64 secsLeft = now.secsTo(expireDateTime_);
        if (secsLeft <= 0)
        {
            triggerAlert();
        }
        else
        {
            QTime t = QTime(0, 0).addSecs(secsLeft);
            mainScreen_->statusLabel()->setText("Time Remaining: " + t.toString("HH:mm:ss"));
        }
    }
}

void standUP::onApplyInputTime()
{
    if (isAlerting_)
    {
        dismissAlert();
    }

    QString input = mainScreen_->timeInput()->text().trimmed();
    QDateTime now = QDateTime::currentDateTime();

    if (input.startsWith("+"))
    {
        bool ok = false;
        int mins = input.mid(1).toInt(&ok);
        if (ok && mins > 0)
        {
            expireDateTime_ = now.addSecs(mins * 60);
            startTimerExecution();
        }
        else
        {
            QMessageBox::warning(this, "Invalid Input", "Use format +[minutes], e.g., +15");
        }
    }
    else
    {
        QTime targetTime = QTime::fromString(input, "HH:mm:ss");
        if (targetTime.isValid())
        {
            QDateTime targetDateTime(now.date(), targetTime);
            if (targetDateTime <= now)
            {
                targetDateTime = targetDateTime.addDays(1);
            }
            expireDateTime_ = targetDateTime;
            startTimerExecution();
        }
        else
        {
            QMessageBox::warning(this, "Invalid Input", "Use format hh:mm:ss or +minutes");
        }
    }
}

void standUP::onToggleGoStop()
{
    if (isAlerting_)
    {
        dismissAlert();
        return;
    }

    if (isRunning_)
    {
        stopTimer();
    }
    else
    {
        expireDateTime_ = QDateTime::currentDateTime().addSecs(900);
        startTimerExecution();
    }
}

void standUP::onTogglePauseResume()
{
    if (!isRunning_)
    {
        return;
    }

    if (!isPaused_)
    {
        isPaused_ = true;
        remainingSeconds_ = std::max<qint64>(0, QDateTime::currentDateTime().secsTo(expireDateTime_));
        mainScreen_->pauseResumeButton()->setText("Resume");
        mainScreen_->statusLabel()->setText(
            QString("Status: Paused (%1 left)").arg(QTime(0, 0).addSecs(remainingSeconds_).toString("HH:mm:ss")));
    }
    else
    {
        isPaused_ = false;
        expireDateTime_ = QDateTime::currentDateTime().addSecs(remainingSeconds_);
        mainScreen_->expireTimeLabel()->setText("Expire Time: " + expireDateTime_.toString("HH:mm:ss"));
        mainScreen_->pauseResumeButton()->setText("Pause");
        updateClock();
    }
}

void standUP::triggerAlert()
{
    isRunning_ = false;
    isAlerting_ = true;
    alertKeyIgnoreTimer_.start();
    QString msg = settings_.alertMessage.isEmpty() ? QString("Time to stand up! (Click anywhere to dismiss)") : settings_.alertMessage;
    mainScreen_->statusLabel()->setText(msg);

    audioPlayer_->playAlert();
    systemAlert_->start();

    mainScreen_->goStopButton()->setText("Go");
    mainScreen_->pauseResumeButton()->setEnabled(false);
}

void standUP::dismissAlert()
{
    if (!isAlerting_)
    {
        return;
    }

    isAlerting_ = false;
    alertKeyIgnoreTimer_.invalidate();
    systemAlert_->stop();
    audioPlayer_->stopPlayback();

    mainScreen_->statusLabel()->setText("Status: Idle");
    mainScreen_->expireTimeLabel()->setText("Expire Time: --:--:--");
    mainScreen_->goStopButton()->setText("Go");
    mainScreen_->pauseResumeButton()->setText("Pause");
    mainScreen_->pauseResumeButton()->setEnabled(false);
}

void standUP::onAddMinutes(int minutes)
{
    if (isAlerting_)
    {
        dismissAlert();
    }

    QDateTime now = QDateTime::currentDateTime();
    if (!isRunning_)
    {
        expireDateTime_ = now.addSecs(minutes * 60);
        startTimerExecution();
    }
    else
    {
        if (isPaused_)
        {
            remainingSeconds_ += minutes * 60;
            expireDateTime_ = now.addSecs(remainingSeconds_);
            mainScreen_->statusLabel()->setText(
                QString("Status: Paused (%1 left)").arg(QTime(0, 0).addSecs(remainingSeconds_).toString("HH:mm:ss")));
        }
        else
        {
            expireDateTime_ = expireDateTime_.addSecs(minutes * 60);
        }
        mainScreen_->expireTimeLabel()->setText("Expire Time: " + expireDateTime_.toString("HH:mm:ss"));
    }
}

void standUP::saveSettings()
{
    const QString previousTheme = settings_.theme;
    settings_ = configPanel_->settings();
    updateSessionTheme(previousTheme);
    settings_.save();
    audioPlayer_->configure(settings_);
    systemAlert_->configure(settings_, normalStyleSheet_);
    applyTheme();
    showMainScreen();
}

void standUP::applySettings()
{
    const QString previousTheme = settings_.theme;
    settings_ = configPanel_->settings();
    updateSessionTheme(previousTheme);
    audioPlayer_->configure(settings_);
    systemAlert_->configure(settings_, normalStyleSheet_);
    applyTheme();
    showMainScreen();
}

void standUP::cancelSettings()
{
    configPanel_->applySettings(settings_);
    applyTheme();
    showMainScreen();
}

void standUP::onThemePreview(const QString &theme)
{
    applyTheme(theme);
}

void standUP::showSettings()
{
    audioPlayer_->stopPlayback();
    configPanel_->applySettings(settings_);
    stackedWidget_->setCurrentIndex(1);
}

void standUP::showMainScreen()
{
    audioPlayer_->stopPlayback();
    stackedWidget_->setCurrentIndex(0);
}

void standUP::onOpenStopwatch()
{
    showStopwatchWindow(false);
}

void standUP::onBeginStopwatch()
{
    showStopwatchWindow(true);
}

void standUP::showStopwatchWindow(bool startImmediately)
{
    if (!stopwatchWindow_)
    {
        stopwatchWindow_ = new StopwatchWindow();
        stopwatchWindow_->setStyleSheet(normalStyleSheet_);
    }
    else if (!stopwatchWindow_->isVisible())
    {
        // Reopened after being closed: start fresh rather than resuming the previous run.
        stopwatchWindow_->resetStopwatch();
    }

    stopwatchWindow_->show();
    stopwatchWindow_->raise();
    stopwatchWindow_->activateWindow();

    if (startImmediately)
    {
        stopwatchWindow_->startStopwatch();
    }
}

void standUP::startTimerExecution()
{
    if (isAlerting_)
    {
        dismissAlert();
    }

    isRunning_ = true;
    isPaused_ = false;
    mainScreen_->goStopButton()->setText("Stop");
    mainScreen_->pauseResumeButton()->setEnabled(true);
    mainScreen_->pauseResumeButton()->setText("Pause");
    mainScreen_->expireTimeLabel()->setText("Expire Time: " + expireDateTime_.toString("HH:mm:ss"));
}

void standUP::stopTimer()
{
    if (isAlerting_)
    {
        dismissAlert();
    }

    isRunning_ = false;
    isPaused_ = false;
    systemAlert_->stop();
    audioPlayer_->stopPlayback();
    mainScreen_->goStopButton()->setText("Go");
    mainScreen_->pauseResumeButton()->setText("Pause");
    mainScreen_->pauseResumeButton()->setEnabled(false);
    mainScreen_->statusLabel()->setText("Status: Idle");
    mainScreen_->expireTimeLabel()->setText("Expire Time: --:--:--");
}

void standUP::applyTheme(const QString &themeName)
{
    QString theme = themeName.isEmpty() ? settings_.theme : themeName;
    if (theme == AppSettings::randomThemeName())
    {
        theme = sessionTheme_;
    }
    QString qss;
    if (theme == "Dark")
    {
        qss = "QWidget { background-color: #2b2b2b; color: #ffffff; }"
              "QPushButton { background-color: #3c3f41; color: #ffffff; border: 1px solid #555555; padding: 6px; border-radius: 4px; }"
              "QPushButton:hover { background-color: #484b4d; }"
              "QLineEdit, QComboBox { background-color: #313335; color: #ffffff; border: 1px solid #555555; padding: 4px; }"
              "QCheckBox { color: #ffffff; }";
    }
    else if (theme == "Light")
    {
        qss = "QWidget { background-color: #f0f0f0; color: #000000; }"
              "QPushButton { background-color: #e1e1e1; color: #000000; border: 1px solid #adadad; padding: 6px; border-radius: 4px; }"
              "QPushButton:hover { background-color: #e5f1fb; }"
              "QLineEdit, QComboBox { background-color: #ffffff; color: #000000; border: 1px solid #707070; padding: 4px; }"
              "QCheckBox { color: #000000; }";
    }
    else if (theme == "Red")
    {
        qss = "QWidget { background-color: #3a1c1c; color: #ffcccc; }"
              "QPushButton { background-color: #5c2c2c; color: #ffffff; border: 1px solid #8c3c3c; padding: 6px; border-radius: 4px; }"
              "QPushButton:hover { background-color: #7c3c3c; }"
              "QLineEdit, QComboBox { background-color: #4a2424; color: #ffffff; border: 1px solid #8c3c3c; padding: 4px; }"
              "QCheckBox { color: #ffcccc; }";
    }
    else if (theme == "Green")
    {
        qss = "QWidget { background-color: #1c3a1c; color: #ccffcc; }"
              "QPushButton { background-color: #2c5c2c; color: #ffffff; border: 1px solid #3c8c3c; padding: 6px; border-radius: 4px; }"
              "QPushButton:hover { background-color: #3c7c3c; }"
              "QLineEdit, QComboBox { background-color: #244a24; color: #ffffff; border: 1px solid #3c8c3c; padding: 4px; }"
              "QCheckBox { color: #ccffcc; }";
    }
    else if (theme == "Sunset")
    {
        qss = "QWidget { background-color: #2b141e; color: #ffe8d6; }"
              "QPushButton { background-color: #5c1f2e; color: #ffffff; border: 1px solid #b83a4b; padding: 6px; border-radius: 4px; }"
              "QPushButton:hover { background-color: #78293c; }"
              "QLineEdit, QComboBox { background-color: #3d1a26; color: #ffffff; border: 1px solid #b83a4b; padding: 4px; }"
              "QCheckBox { color: #ffe8d6; }";
    }
    else if (theme == "Sunrise")
    {
        qss = "QWidget { background-color: #fff8f0; color: #3e2008; }"
              "QPushButton { background-color: #ffe0b2; color: #3e2008; border: 1px solid #e67e22; padding: 6px; border-radius: 4px; }"
              "QPushButton:hover { background-color: #ffd180; }"
              "QLineEdit, QComboBox { background-color: #ffffff; color: #3e2008; border: 1px solid #e67e22; padding: 4px; }"
              "QCheckBox { color: #3e2008; }";
    }
    else if (theme == "Spring")
    {
        qss = "QWidget { background-color: #eef7ee; color: #1b381e; }"
              "QPushButton { background-color: #cce8cc; color: #1b381e; border: 1px solid #68a668; padding: 6px; border-radius: 4px; }"
              "QPushButton:hover { background-color: #dbf2db; }"
              "QLineEdit, QComboBox { background-color: #ffffff; color: #1b381e; border: 1px solid #68a668; padding: 4px; }"
              "QCheckBox { color: #1b381e; }";
    }
    else if (theme == "Ocean")
    {
        qss = "QWidget { background-color: #0f202e; color: #d8f0fa; }"
              "QPushButton { background-color: #1b3a52; color: #ffffff; border: 1px solid #2a6b8f; padding: 6px; border-radius: 4px; }"
              "QPushButton:hover { background-color: #244f70; }"
              "QLineEdit, QComboBox { background-color: #142b3d; color: #d8f0fa; border: 1px solid #2a6b8f; padding: 4px; }"
              "QCheckBox { color: #d8f0fa; }";
    }
    else if (theme == "Brown")
    {
        qss = "QWidget { background-color: #2d2118; color: #f5ebe0; }"
              "QPushButton { background-color: #4e3829; color: #ffffff; border: 1px solid #7d5a42; padding: 6px; border-radius: 4px; }"
              "QPushButton:hover { background-color: #634735; }"
              "QLineEdit, QComboBox { background-color: #38291f; color: #ffffff; border: 1px solid #7d5a42; padding: 4px; }"
              "QCheckBox { color: #f5ebe0; }";
    }
    else if (theme == "Ice")
    {
        qss = "QWidget { background-color: #edf5fc; color: #0d233a; }"
              "QPushButton { background-color: #d4e8f7; color: #0d233a; border: 1px solid #72aee6; padding: 6px; border-radius: 4px; }"
              "QPushButton:hover { background-color: #bfe0f7; }"
              "QLineEdit, QComboBox { background-color: #ffffff; color: #0d233a; border: 1px solid #72aee6; padding: 4px; }"
              "QCheckBox { color: #0d233a; }";
    }
    else if (theme == "Post Modern Tech")
    {
        qss = "QWidget { background-color: #151225; color: #ecf7ff; }"
              "QPushButton { background-color: #262044; color: #ecf7ff; border: 1px solid #00e5ff; padding: 6px; border-radius: 4px; }"
              "QPushButton:hover { background-color: #3a2f66; }"
              "QLineEdit, QComboBox { background-color: #1c1830; color: #9df6ff; border: 1px solid #ff4fa3; padding: 4px; }"
              "QCheckBox { color: #ecf7ff; }";
    }
    else if (theme == "liquid Glass")
    {
        qss = "QWidget { background-color: #dceaf4; color: #1d3a4a; }"
              "QPushButton { background-color: rgba(255, 255, 255, 150); color: #123043; border: 1px solid rgba(120, 180, 210, 180); padding: 6px; border-radius: 8px; }"
              "QPushButton:hover { background-color: rgba(255, 255, 255, 210); }"
              "QLineEdit, QComboBox { background-color: rgba(255, 255, 255, 190); color: #123043; border: 1px solid rgba(120, 180, 210, 180); padding: 4px; }"
              "QCheckBox { color: #1d3a4a; }";
    }

    normalStyleSheet_ = qss;
    setStyleSheet(qss);
    if (stopwatchWindow_)
    {
        stopwatchWindow_->setStyleSheet(qss);
    }
    systemAlert_->configure(settings_, normalStyleSheet_);
}

QString standUP::pickRandomTheme() const
{
    const QStringList &themes = AppSettings::themeNames();
    return themes.at(QRandomGenerator::global()->bounded(static_cast<int>(themes.size())));
}

void standUP::updateSessionTheme(const QString &previousTheme)
{
    if (settings_.theme != AppSettings::randomThemeName())
    {
        sessionTheme_ = settings_.theme;
    }
    else if (previousTheme != AppSettings::randomThemeName())
    {
        // Keep the current session's theme when saving other settings,
        // but roll a fresh one when the user switches to Random.
        sessionTheme_ = pickRandomTheme();
    }
}
