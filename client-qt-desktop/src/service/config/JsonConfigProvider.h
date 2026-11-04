#pragma once

#include "IConfigProvider.h"
#include <QJsonObject>
#include <QString>

class JsonConfigProvider : public IConfigProvider
{
public:
    JsonConfigProvider(const QString& filePath);
    ~JsonConfigProvider() override = default;

    bool load();
    QString filePath() const { return m_filePath; }

    QString value(const QString& key, const QString& defaultValue = QString()) override;
    int valueInt(const QString& key, int defaultValue = 0) override;
    bool contains(const QString& key) override;

private:
    QString getNestedValue(const QString& key, const QJsonObject& obj) const;

    QString m_filePath;
    QJsonObject m_data;
};
