#pragma once

#include <QString>

class IConfigProvider
{
public:
    virtual ~IConfigProvider() = default;
    virtual QString value(const QString& key, const QString& defaultValue = QString()) = 0;
    virtual int valueInt(const QString& key, int defaultValue = 0) = 0;
    virtual bool contains(const QString& key) = 0;
};
