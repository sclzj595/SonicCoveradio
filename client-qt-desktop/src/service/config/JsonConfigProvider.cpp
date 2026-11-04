#include "JsonConfigProvider.h"
#include "utils/Logger.hpp"
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>

JsonConfigProvider::JsonConfigProvider(const QString& filePath)
    : m_filePath(filePath)
{
}

bool JsonConfigProvider::load()
{
    QFile file(m_filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        LOG_WARN("[JsonConfigProvider]" << "cannot open config file:" << m_filePath);
        return false;
    }

    QByteArray data = file.readAll();
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError) {
        LOG_WARN("[JsonConfigProvider]" << "parse error:" << error.errorString());
        return false;
    }

    if (!doc.isObject()) {
        LOG_WARN("[JsonConfigProvider]" << "config is not an object");
        return false;
    }

    m_data = doc.object();
    LOG_INFO("[JsonConfigProvider]" << "loaded config from:" << m_filePath);
    return true;
}

QString JsonConfigProvider::value(const QString& key, const QString& defaultValue)
{
    QString result = getNestedValue(key, m_data);
    return result.isEmpty() ? defaultValue : result;
}

int JsonConfigProvider::valueInt(const QString& key, int defaultValue)
{
    QString val = getNestedValue(key, m_data);
    bool ok = false;
    int result = val.toInt(&ok);
    return ok ? result : defaultValue;
}

bool JsonConfigProvider::contains(const QString& key)
{
    return !getNestedValue(key, m_data).isEmpty();
}

QString JsonConfigProvider::getNestedValue(const QString& key, const QJsonObject& obj) const
{
    QStringList parts = key.split('.');
    QJsonValue current = obj;

    for (const QString& part : parts) {
        if (!current.isObject()) {
            return QString();
        }
        current = current.toObject()[part];
        if (current.isUndefined()) {
            return QString();
        }
    }

    if (current.isString()) {
        return current.toString();
    } else if (current.isDouble()) {
        return QString::number(static_cast<int>(current.toDouble()));
    } else if (current.isBool()) {
        return current.toBool() ? "true" : "false";
    }

    return QString();
}
