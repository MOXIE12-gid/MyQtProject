#include "DBHelper.h"
#include <QSqlError>
#include <QDebug>      // 用于打印错误信息
#include <QSqlQuery>

DBHelper *DBHelper::instance = 0;

DBHelper::DBHelper()
{
    // 构造函数：指定SQLite驱动
    db = QSqlDatabase::addDatabase("QSQLITE");
}

DBHelper *DBHelper::getInstance()
{
    // 单例模式：懒汉式初始化
    if(0 == instance) {
        instance = new DBHelper;
    }
    return instance;
}

bool DBHelper::createConnect()
{
    // 设置数据库文件名，打开连接
    db.setDatabaseName("cloud.db");
    bool isOpen = db.open();
    if (!isOpen) {
        qDebug() << "数据库连接失败：" << db.lastError().text();
    } else {
        qDebug() << "数据库连接成功！";
    }
    return isOpen;
}

bool DBHelper::destoryConnect()
{
    // 关闭数据库连接
    db.close();
    qDebug() << "数据库连接已关闭";
    return true;
}

bool DBHelper::createTables()
{
    // 检查数据库是否已打开
    if (!db.isOpen()) {
        qDebug() << "创建表失败：数据库未连接！";
        return false;
    }

    // 执行建表SQL
    QSqlQuery query;
    QString createSql = "CREATE TABLE IF NOT EXISTS tb_user("
                        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                        "name CHAR(64) NOT NULL UNIQUE,"
                        "passwd CHAR(64) NOT NULL,"
                        "online INTEGER DEFAULT 0)";

    bool isSuccess = query.exec(createSql);
    if (!isSuccess) {
        qDebug() << "创建tb_user表失败：" << query.lastError().text();
    } else {
        qDebug() << "tb_user表创建成功（或已存在）！";
    }
    return isSuccess;
}
