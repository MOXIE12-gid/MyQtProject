#include "CloudServer.h"
#include "ui_CloudServer.h"
#include "MyTcpServer.h"
#include <QHostAddress>

CloudServer::CloudServer(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::CloudServer)
{
    ui->setupUi(this);
    loadConfig();

    MyTcpServer::getInstance().listen(QHostAddress(QHostAddress::Any),m_Port);
}

CloudServer::~CloudServer()
{
    delete ui;
}

void CloudServer::loadConfig()
{
    QFile file(":/server.cfg");
    file.open(QIODevice::ReadOnly);
    {
        QByteArray data = file.readAll();
        QString strData = data;
        qDebug() << strData;

        strData.replace("\n"," ");
        strData.replace("\r"," ");

        //qDebug() << strData;
        QStringList strList = strData.split(" ");
        qDebug() << strList;
        m_strIP = strList.at(0);
        m_Port = strList.at(2).toShort();
        qDebug() << m_strIP << m_Port;

    }
}



