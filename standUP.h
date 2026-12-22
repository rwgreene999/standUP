#pragma once

#include <QDateTime>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include "AppSettings.h"

class MainScreen;
class ConfigurationPanel;
class AudioPlayer;
class SystemAlert;
class StopwatchWindow;

class standUP : public QWidget
{
    Q_OBJECT
public:
    explicit standUP(QWidget *parent = nullptr);
    ~standUP() override;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void updateClock();
    void onApplyInputTime();
    void onToggleGoStop();
    void onTogglePauseResume();
    void triggerAlert();
    void dismissAlert();
    void onAddMinutes(int minutes);
    void saveSettings();
    void applySettings();
    void cancelSettings();
    void onThemePreview(const QString &theme);
    void showSettings();
    void showMainScreen();
    void onOpenStopwatch();
    void onBeginStopwatch();

private:
    void startTimerExecution();
    void stopTimer();
    void showStopwatchWindow(bool startImmediately);
    void applyTheme(const QString &themeName = QString());
    QString pickRandomTheme() const;
    void updateSessionTheme(const QString &previousTheme);

    QStackedWidget *stackedWidget_ = nullptr;
    MainScreen *mainScreen_ = nullptr;
    ConfigurationPanel *configPanel_ = nullptr;
    StopwatchWindow *stopwatchWindow_ = nullptr;
    QTimer *clockTimer_ = nullptr;
    QTimer *countdownTimer_ = nullptr;
    QDateTime expireDateTime_;
    bool isRunning_ = false;
    bool isPaused_ = false;
    bool isAlerting_ = false;
    QElapsedTimer alertKeyIgnoreTimer_;
    qint64 remainingSeconds_ = 0;

    AppSettings settings_;
    AudioPlayer *audioPlayer_ = nullptr;
    SystemAlert *systemAlert_ = nullptr;
    QString normalStyleSheet_;
    QString sessionTheme_;
};
