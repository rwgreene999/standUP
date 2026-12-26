#pragma once

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QString>
#include <QStringList>

struct AppSettings
{
    // Concrete choices (the "Random" entries are added by the settings panel).
    static const QStringList &themeNames()
    {
        static const QStringList names = {
            "Dark", "Light", "Red", "Green", "Sunset",
            "Sunrise", "Spring", "Ocean", "Brown", "Ice",
            "Post Modern Tech", "liquid Glass"};
        return names;
    }

    static QString randomThemeName() { return QStringLiteral("Random"); }

    static const QStringList &builtInSoundNames()
    {
        static const QStringList names = {
            "High Beep", "Low Beep", "Triple Low Beep", "Frog", "Hummingbird",
            "Sonar Ping", "Wind Chime", "Wabble", "Fairy Walk", "Whoop Whoop", "Twinkle",
            "Canon in D Minor", "Carol of the Bells"};
        return names;
    }

    static QString randomSoundName() { return QStringLiteral("Random Sound"); }

    static constexpr int defaultRepeatMaxMinutes = 30;
    static constexpr int maxRepeatMinutes = 120;

    QString soundType = "High Beep";
    QString customSoundPath;
    bool repeatSound = false;
    int repeatSoundMinutes = 5;
    int repeatSoundMaxMinutes = defaultRepeatMaxMinutes;
    bool flashScreen = true;
    QString flashColor = "yellow";
    QString alertMessage = "Time to stand up! (Click anywhere to dismiss)";
    QString theme = "Dark";

    static QString configFilePath()
    {
        const QString dirPath = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/standUP";
        return dirPath + "/settings.json";
    }

    void load()
    {
        const QString path = configFilePath();
        QFile file(path);
        if (!file.exists() || !file.open(QIODevice::ReadOnly))
        {
            return;
        }

        const QByteArray data = file.readAll();
        file.close();

        QJsonParseError parseError;
        const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
        if (parseError.error != QJsonParseError::NoError || !doc.isObject())
        {
            return;
        }

        const QJsonObject obj = doc.object();
        if (obj.contains("soundType") && obj["soundType"].isString())
        {
            soundType = obj["soundType"].toString();
            if (soundType == "Default Beep")
            {
                soundType = "High Beep";
            }
        }
        if (obj.contains("customSoundPath") && obj["customSoundPath"].isString())
        {
            customSoundPath = obj["customSoundPath"].toString();
        }
        if (obj.contains("repeatSound") && obj["repeatSound"].isBool())
        {
            repeatSound = obj["repeatSound"].toBool();
        }
        if (obj.contains("repeatSoundMinutes"))
        {
            if (obj["repeatSoundMinutes"].isDouble())
            {
                repeatSoundMinutes = obj["repeatSoundMinutes"].toInt(repeatSoundMinutes);
            }
            else if (obj["repeatSoundMinutes"].isString())
            {
                bool ok = false;
                const int value = obj["repeatSoundMinutes"].toString().toInt(&ok);
                if (ok)
                {
                    repeatSoundMinutes = value;
                }
            }
            if (repeatSoundMinutes < 1)
            {
                repeatSoundMinutes = 1;
            }
            else if (repeatSoundMinutes > maxRepeatMinutes)
            {
                repeatSoundMinutes = maxRepeatMinutes;
            }
        }
        if (obj.contains("repeatSoundMaxMinutes"))
        {
            if (obj["repeatSoundMaxMinutes"].isDouble())
            {
                repeatSoundMaxMinutes = obj["repeatSoundMaxMinutes"].toInt(repeatSoundMaxMinutes);
            }
            else if (obj["repeatSoundMaxMinutes"].isString())
            {
                bool ok = false;
                const int value = obj["repeatSoundMaxMinutes"].toString().toInt(&ok);
                if (ok)
                {
                    repeatSoundMaxMinutes = value;
                }
            }
            if (repeatSoundMaxMinutes < 1)
            {
                repeatSoundMaxMinutes = 1;
            }
            else if (repeatSoundMaxMinutes > maxRepeatMinutes)
            {
                repeatSoundMaxMinutes = maxRepeatMinutes;
            }
        }
        if (obj.contains("flashScreen") && obj["flashScreen"].isBool())
        {
            flashScreen = obj["flashScreen"].toBool();
        }
        if (obj.contains("flashColor") && obj["flashColor"].isString())
        {
            flashColor = obj["flashColor"].toString();
        }
        if (obj.contains("alertMessage") && obj["alertMessage"].isString())
        {
            alertMessage = obj["alertMessage"].toString();
        }
        if (obj.contains("theme") && obj["theme"].isString())
        {
            theme = obj["theme"].toString();
        }
    }

    void save() const
    {
        const QString path = configFilePath();
        const QFileInfo fileInfo(path);
        QDir dir = fileInfo.dir();
        if (!dir.exists())
        {
            dir.mkpath(".");
        }

        QJsonObject obj;
        obj["soundType"] = soundType;
        obj["customSoundPath"] = customSoundPath;
        obj["repeatSound"] = repeatSound;
        obj["repeatSoundMinutes"] = repeatSoundMinutes;
        obj["repeatSoundMaxMinutes"] = repeatSoundMaxMinutes;
        obj["flashScreen"] = flashScreen;
        obj["flashColor"] = flashColor;
        obj["alertMessage"] = alertMessage;
        obj["theme"] = theme;

        const QJsonDocument doc(obj);
        QFile file(path);
        if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        {
            file.write(doc.toJson(QJsonDocument::Indented));
            file.close();
        }
    }
};
