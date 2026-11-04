#pragma once

#include "IConfigProvider.h"
#include <memory>
#include <QString>

class ConfigService
{
public:
    ConfigService() = default;
    ~ConfigService() = default;

    void initialize(std::unique_ptr<IConfigProvider> provider);
    void initializeFromFile(const QString& filePath);

    QString value(const QString& key, const QString& defaultValue = QString());
    int valueInt(const QString& key, int defaultValue = 0);
    bool contains(const QString& key);

    QString apiBaseUrl() const;

private:
    std::unique_ptr<IConfigProvider> m_provider;
};
