#include "MyTcpServer.h"
#include "QDebug"

MyTcpServer::MyTcpServer()
{

}

MyTcpServer &MyTcpServer::getInstance()
{
    static MyTcpServer instance;
    return instance;
}

void MyTcpServer::incomingConnection(qintptr socketDescriptor)
{
    qDebug() << "new client connect ";
    MyTcpSocket * tcpSocket = new MyTcpSocket;
    tcpSocket->setSocketDescriptor(socketDescriptor);

    m_tcpSocketList.append(tcpSocket);

    //关联对应的tcpsocket下线信号
    connect(tcpSocket,SIGNAL(offline(MyTcpSocket*)),this,SLOT(deleteSocket(MyTcpSocket*)));
}

void MyTcpServer::sendto(const char *name, PDU *pdu)
{
    if(NULL == name || pdu ==NULL)
        return;
    QString strName = name;
    for(int i = 0; i < m_tcpSocketList.size();i++)
    {
        if(m_tcpSocketList.at(i)->getUserName() == strName)
        {
            m_tcpSocketList.at(i)->write((char *)pdu, pdu->usPDULen);
            break;
        }
    }
}

void MyTcpServer::deleteSocket(MyTcpSocket *socket)
{
    //输出当前登陆的用户列表
    qDebug() <<  "Login list:";
    for(int i = 0; i < m_tcpSocketList.size(); i++)
    {
        qDebug() << m_tcpSocketList.at(i)->getUserName();
    }

    //用迭代器删除tcpsocket
    QList<MyTcpSocket *>::iterator iter = m_tcpSocketList.begin();
    for(; iter != m_tcpSocketList.end(); iter++)
    {
        if(socket == *iter)
        {
            //删除指针指向的对象
            //delete *iter;
            //*iter = NULL;
            //删除list列表中的指针
            m_tcpSocketList.erase(iter);

            break;
        }
    }

    //输出当前登陆的用户列表
    qDebug() <<  "Login list:";
    for(int i = 0; i < m_tcpSocketList.size(); i++)
    {
        qDebug() << m_tcpSocketList.at(i)->getUserName();
    }

}
