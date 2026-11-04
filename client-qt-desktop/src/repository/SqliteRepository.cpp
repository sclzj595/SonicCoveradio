#include "SqliteRepository.h"
#include <QSqlError>
#include <QSqlQuery>

bool SqliteRepository::execQuery(QSqlQuery& q) const
{
    bool ok = q.exec();
    return ok;
}
