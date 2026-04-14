#ifndef MYTCPSOCKET_H
#define MYTCPSOCKET_H

#include <QTcpSocket>
#include <QDebug>
#include <QStringList>
#include <QFile>
#include <QTimer>
#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>
#include <QCryptographicHash>

#include "protocol.h"
#include "DBHelper.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <shobjidl.h>
#include <objbase.h>
#endif

class MyTcpSocket : public QTcpSocket
{
    Q_OBJECT
public:
    MyTcpSocket();
    bool handleUserRegist(const char *name, const char *passwd);
    int handleUserLogin(const char *name, const char *passwd);
    QString getUserName();
    int handleUserCancel(const char *name, const char *passwd);

    // 核心修改：增加 excludeName 参数，用于排除当前客户端用户名
    QStringList handleALLonlineUser(const QString &excludeName = "");

    int handleSearchUser(const char *name);
    int handleAddFriend(const char *srcName, const char *perName);
    int handleAddFriendAgree(const char *srcName, const char *perName);
    QStringList handleOnlineFriend(const char *name);
    int handledDeleteFriend(const char *srcName, const char *perName);

    bool deleteDir(QString path);
    bool handleSaveFileInfo(const char *filepath, const char *md5);
    bool handleFileIsExited(char *fileName, const char *md5);

    void sendDownloadFileContent(qint64 offset);

    bool copyDir(QString srcDir, QString desDir);

    bool handleCreateFileLink(QString filpath, QString link, QString createTime, int timeout);
    int handleGetFileFromLink(QString link, char *filePath);

    bool createWindowsShortcut(const QString &targetPath, const QString &shortcutPath);
    QString resolveWindowsShortcut(const QString &shortcutPath);
    QString displayFileNameForClient(const QFileInfo &fileInfo);
    bool isShortcutFile(const QFileInfo &fileInfo);

    QString resolveEntryPath(const QString &dirPath, const QString &displayName);
    QString actualNameFromDisplayName(const QString &dirPath, const QString &displayName);

public slots:
    void recvMsg();
    // 处理用户下线
    void handleUserOffline();

private:
    QString m_userName;

    QFile m_uploadFile;
    qint64 m_uploadFileRecved;
    qint64 m_uploadFileSize;
    QString m_uploadFileMd5;
    bool m_uploading;
    QString m_curDirPath;

    // 下载真实文件路径
    QString m_downLoadFilepath;

signals:
    // 发送下线信号给 mytcpserver，释放 list 中相应的对象
    void offline(MyTcpSocket *socket);
};

#endif // MYTCPSOCKET_H
