#include "ConfigService.h"
#include "JsonConfigProvider.h"
#include "utils/Logger.hpp"
#include <QCoreApplication>
#include <QDir>

void ConfigService::initialize(std::unique_ptr<IConfigProvider> provider)
{
    m_provider = std::move(provider);
    LOG_INFO("[ConfigService]" << "initialized with custom provider");
}

void ConfigService::initializeFromFile(const QString& filePath)
{
    QString absPath = filePath;
    if (!QDir::isAbsolutePath(filePath)) {
        absPath = QCoreApplication::applicationDirPath() + "/" + filePath;
    }

    auto provider = std::make_unique<JsonConfigProvider>(absPath);
    if (provider->load()) {
        m_provider = std::move(provider);
        LOG_INFO("[ConfigService]" << "initialized from file:" << absPath);
        LOG_INFO("[ConfigService]" << "api.baseUrl=" << apiBaseUrl());
    } else {
        LOG_WARN("[ConfigService]" << "failed to load config file:" << absPath);
        LOG_WARN("[ConfigService]" << "using default values");
    }
}

QString ConfigService::value(const QString& key, const QString& defaultValue)
{
    if (!m_provider) {
        return defaultValue;
    }
    return m_provider->value(key, defaultValue);
}

int ConfigService::valueInt(const QString& key, int defaultValue)
{
    if (!m_provider) {
        return defaultValue;
    }
    return m_provider->valueInt(key, defaultValue);
}

bool ConfigService::contains(const QString& key)
{
    if (!m_provider) {
        return false;
    }
    return m_provider->contains(key);
}

QString ConfigService::apiBaseUrl() const
{
    if (!m_provider) {
        return QString("http://127.0.0.1:8081/api");
    }

    QString host = m_provider->value("network.host", "127.0.0.1");
    int port = m_provider->valueInt("network.port", 8081);
    QString prefix = m_provider->value("network.prefix", "/api");

    return QString("http://%1:%2%3").arg(host).arg(port).arg(prefix);
}
