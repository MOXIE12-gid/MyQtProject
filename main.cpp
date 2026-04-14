#include "CloudServer.h"
#include <QApplication>
#include "DBHelper.h"


int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // 1. 获取DBHelper单例
    DBHelper *helper = DBHelper::getInstance();

    // 2. 创建数据库连接（自动生成cloud.db）
    if (!helper->createConnect()) {
        qDebug() << "数据库连接失败，程序退出！";
        return -1;
    }

    // 3. 创建tb_user表
    helper->createTables();

    QSqlQuery query;
    query.exec("select * from tb_user");
    while(query.next())
    {
        int id = query.value(0).toInt();
        QString name = query.value(1).toString();
        QString passwd = query.value(2).toString();
        int online = query.value(3).toInt();

        qDebug() << id << name << passwd << online;
    }


    // 4. 启动服务端窗口
    CloudServer w;
    w.show();

    // 5. 程序退出前关闭数据库连接
    int ret = a.exec();
    helper->destoryConnect();

    return ret;
}
