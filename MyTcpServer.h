#ifndef MYTCPSERVER_H
#define MYTCPSERVER_H

#include <QTcpServer>
#include "MyTcpSocket.h"
#include <QList>
#include <protocol.h>

class MyTcpServer : public QTcpServer
{
    Q_OBJECT
public:
    MyTcpServer();
    static MyTcpServer &getInstance();

    virtual void incomingConnection(qintptr socketDescriptor);

    void sendto(const char *name, PDU *pdu);

private:
    //用于管理所有的tcpsocket
    QList<MyTcpSocket *> m_tcpSocketList;
public slots:
    void deleteSocket(MyTcpSocket *socket);
};

#endif // MYTCPSERVER_H
