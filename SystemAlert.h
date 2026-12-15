#pragma once

#include <QObject>
#include <QTimer>
#include <QWidget>

#include "AppSettings.h"

class SystemAlert : public QObject
{
    Q_OBJECT
public:
    explicit SystemAlert(QWidget *targetWindow, QObject *parent = nullptr);

    void configure(const AppSettings &settings, const QString &normalStyleSheet);
    void start();
    void stop();
    bool isAlerting() const { return isAlerting_; }

private slots:
    void toggleFlash();

private:
    QWidget *targetWindow_ = nullptr;
    QTimer *flashTimer_ = nullptr;
    bool flashState_ = false;
    bool flashEnabled_ = false;
    QString flashColor_ = "yellow";
    bool isAlerting_ = false;
    QString normalStyleSheet_;
};
