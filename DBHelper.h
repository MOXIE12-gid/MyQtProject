#ifndef DBHELPER_H
#define DBHELPER_H

#include <QSqlDatabase>
#include <QSqlError>
#include <QDebug>      // 用于打印错误信息
#include <QSqlQuery>

class DBHelper
{
private:
    static DBHelper *instance;
    QSqlDatabase db;

public:
    DBHelper();
    static DBHelper *getInstance();
    bool createConnect();
    bool destoryConnect();
    bool createTables();            // 新增：创建数据库表

};

#endif // DBHELPER_H
