#pragma once

#include <QElapsedTimer>
#include <QMap>
#include <QObject>
#include <QStringList>

#include "AppSettings.h"

class QAudioOutput;
class QMediaPlayer;
class QTimer;

class AudioPlayer : public QObject
{
    Q_OBJECT
public:
    explicit AudioPlayer(QObject *parent = nullptr);
    ~AudioPlayer() override;

    void configure(const AppSettings &settings);
    void playAlert();
    void playPreview(const QString &soundTypeOrPath);
    void stopPlayback();
    bool isPlaying() const;

signals:
    void alertRepeatLimitReached();

private slots:
    void onPlaybackFinished();
    void onAlertPlayLimitTimeout();
    void onAlertRetryTimeout();
    void onAlertRepeatDeadlineTimeout();
    void updateCustomVolume();

private:
    enum class PlaybackMode
    {
        None,
        Preview,
        AlertBuiltIn,
        AlertCustom
    };

    void playFile(const QString &filePath);
    void playBuiltInSound(const QString &soundName);
    void startBuiltInAlert(const QString &soundName);
    void startBuiltInBurst();
    void startCustomAlert(const QString &filePath);
    void startCustomPlayback();
    void finishCustomAlert();
    void playRandomSound();
    QString pickRandomSound();
    QStringList randomSoundPool() const;
    QString ensureBuiltInSoundFile(const QString &soundName);
    void armRepeatDeadline();
    void scheduleRepeat();

    QMediaPlayer *player_ = nullptr;
    QAudioOutput *audioOutput_ = nullptr;
    QTimer *burstTimer_ = nullptr;
    QTimer *retryTimer_ = nullptr;
    QTimer *repeatDeadlineTimer_ = nullptr;
    QTimer *volumeRampTimer_ = nullptr;
    QElapsedTimer volumeRampElapsed_;
    PlaybackMode mode_ = PlaybackMode::None;
    QString activeBuiltInName_;
    QString activeCustomPath_;
    AppSettings settings_;
    QMap<QString, QString> builtInSoundPaths_;
    QString lastRandomSound_;
};
