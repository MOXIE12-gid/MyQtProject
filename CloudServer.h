#ifndef CLOUDSERVER_H
#define CLOUDSERVER_H

#include <QWidget>
#include <QFile>
#include <QDebug>
#include <QMessageBox>
#include <QTcpSocket>


QT_BEGIN_NAMESPACE
namespace Ui { class CloudServer; }
QT_END_NAMESPACE

class CloudServer : public QWidget
{
    Q_OBJECT

public:
    CloudServer(QWidget *parent = nullptr);
    ~CloudServer();
    void loadConfig();


private:
    Ui::CloudServer *ui;
    QString m_strIP;
    quint16 m_Port;
};
#endif // CLOUDSERVER_H
