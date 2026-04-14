#include "MyTcpSocket.h"
#include "protocol.h"
#include <QDebug>  // 确保包含qDebug头文件
#include "DBHelper.h"
#include "MyTcpServer.h"
#include "QDir"
#include <QFileInfoList>
#include <QCryptographicHash>
#include <QUuid>
#include <QDateTime>

MyTcpSocket::MyTcpSocket()
{
    connect(this,SIGNAL(readyRead()),this,SLOT(recvMsg()));
    connect(this,SIGNAL(disconnected()),this,SLOT(handleUserOffline()));
    m_uploading = false;
}

bool MyTcpSocket::handleUserRegist(const char *name, const char *passwd)
{
    bool res = false;

    if(NULL == name || NULL == passwd)
        return false;

    DBHelper *helper = DBHelper::getInstance();
    if(helper->createConnect())
    {
        QSqlQuery query;
        query.prepare("insert into tb_user(name,passwd) values(:name,:passwd)");
        query.bindValue(":name",name);
        query.bindValue(":passwd",passwd);
        res = query.exec();
        if(!res)
        {
            const QSqlError &error = query.lastError();
            qDebug() << error.text();
        }
    }
    helper->destoryConnect();

    return res;
}

/*
*参数:name:用户名：passwd: 密码
*返回值: int 0:登陆成功；1：参数错误；2：用户名或密码错误；3：用户已经在线
*/

int MyTcpSocket::handleUserLogin(const char *name, const char *passwd)
{
    int res = 1;


    if(NULL == name || NULL == passwd)
        return false;

    DBHelper *helper = DBHelper::getInstance();
    if(helper->createConnect())
    {
        QSqlQuery query;
        query.prepare("select id,name,passwd,online from tb_user where name=:name and passwd=:passwd");
        query.bindValue(":name",name);
        query.bindValue(":passwd",passwd);
        if(query.exec())
        {
            if(query.next())
            {
                int id = query.value(0).toInt();
                QString q_name = query.value(1).toString();
                QString q_passwd = query.value(2).toString();
                int online = query.value(3).toInt();

                qDebug() << "handleUserLogin" << id << q_name << q_passwd << online;

                if(online == 0)
                {
                    //登陆成功以后online =1
                    query.prepare("update tb_user set online=1 where id=:id");
                    query.bindValue(":id",id);
                    if(!query.exec())
                    {
                        const QSqlError &error = query.lastError();
                        qDebug() << "sqlerror update online=1:" <<error.text();
                    }

                    m_userName = q_name;
                    res =  0;
                }
                else
                {
                    helper->destoryConnect();
                    return 3;
                }
            }
            else
            {
                helper->destoryConnect();
                return 2;
            }
        }
        else
        {
            const QSqlError &error = query.lastError();
            qDebug() << error.text();
        }
    }
    helper->destoryConnect();

    return res;
}

QString MyTcpSocket::getUserName()
{
    return m_userName;
}

int MyTcpSocket::handleUserCancel(const char *name, const char *passwd)
{
    int res = 1;

    if(NULL == name || NULL == passwd)
        return 1;

    DBHelper *helper = DBHelper::getInstance();
    if(helper->createConnect())
    {
        QSqlQuery query;
        //验证用户名和密码
        query.prepare("select id,name,passwd,online from tb_user where name=:name and passwd=:passwd");
        query.bindValue(":name",name);
        query.bindValue(":passwd",passwd);
        if(query.exec())
        {
            if(query.next())
            {
                //在删除用户信息之前删除好友信息
                query.prepare("delete from tb_friend where (id IN (select id from tb_user where name=:name1)) "
                              "or (friendid IN (select id from tb_user where name=:name2))");
                query.bindValue(":name1",name);
                query.bindValue(":name2",passwd);
                if(!query.exec())
                {
                    const QSqlError &error = query.lastError();
                    qDebug() << "sqlerror:" << error.text();
                }

                //删除自身信息
                query.prepare("delete from tb_user where name=:name and passwd=:passwd");
                query.bindValue(":name",name);
                query.bindValue(":passwd",passwd);

                if(query.exec())
                {
                    res = 0;
                }
                else
                {
                    const QSqlError &error = query.lastError();
                    qDebug() << error.text();
                }
            }
            else
            {
                res = 1;
            }

        }


    }
    helper->destoryConnect();

    return res;
}

QStringList MyTcpSocket::handleALLonlineUser(const QString &excludeName)
{
    QStringList result;
    result.clear();

    DBHelper *helper = DBHelper::getInstance();
    if(helper->createConnect())
    {
        QSqlQuery query;
        query.prepare("select name from tb_user where online=1");
        if(query.exec())
        {
            while(query.next())
            {
                QString userName = query.value(0).toString();
                // 核心过滤：跳过当前请求客户端的用户名
                if (userName != excludeName && !excludeName.isEmpty()) {
                    result.append(userName);
                }
                // 兼容无参数调用（保留原有逻辑）
                else if (excludeName.isEmpty()) {
                    result.append(userName);
                }
            }
        }
        else
        {
            const QSqlError &error = query.lastError();
            qDebug() << "sqlerror:" << error.text();
        }
    }
    helper->destoryConnect();
    return result;
}


/*
*参数:name:用户名
*返回值:-1 :无此用户；1：用户在线；0：用户不在线；
*/

int MyTcpSocket::handleSearchUser(const char *name)
{
    if(NULL == name)
        return -1;

    int res = -1;

    DBHelper *helper = DBHelper::getInstance();
    if(helper->createConnect())
    {
        QSqlQuery query;
        query.prepare("select name,online from tb_user where name=:name");
        query.bindValue(":name",name);
        if(query.exec())
        {
            if(query.next())
            {
                int online = query.value(1).toInt();
                if(online == 1)
                    res = 1;
                else
                    res = 0;
            }
            else
            {
                res = -1;
            }
        }
        else
        {
            const QSqlError &error = query.lastError();
            qDebug() << "sqlerror:" << error.text();
        }
    }
    helper->destoryConnect();
    return res;

}


/*
*返回值:-1 :错误；0：已经是好友；1：不是好友,用户在线 2；不是好友，用户不在线 3：对方不存在
*/

int MyTcpSocket::handleAddFriend(const char *srcName, const char *perName)
{
    int res = -1;
    qDebug() << "===== 开始处理添加好友 =====";
    qDebug() << "srcName:" << srcName << " perName:" << perName;

    // 1. 校验参数
    if(NULL == srcName || NULL == perName || strlen(srcName) == 0 || strlen(perName) == 0)
    {
        qDebug() << "错误：srcName或perName为空";
        return res;
    }

    DBHelper *helper = DBHelper::getInstance();
    qDebug() << "尝试连接数据库...";
    // 2. 校验数据库连接
    if(helper->createConnect())
    {
        qDebug() << "数据库连接成功";
        QSqlQuery query;
        // 关键修复1：SQL 改为单行，避免解析器识别参数失败
        QString checkFriendSql =
            "SELECT * FROM tb_friend WHERE "
            "(id=(SELECT id FROM tb_user WHERE name=:srcName) AND friendid=(SELECT id FROM tb_user WHERE name=:perName)) "
            "OR "
            "(id=(SELECT id FROM tb_user WHERE name=:perName) AND friendid=(SELECT id FROM tb_user WHERE name=:srcName))";

        // 关键修复2：清空原有参数，确保绑定干净
        query.clear();
        query.prepare(checkFriendSql);

        // 绑定参数（转UTF8，兼容中文）
        QString srcNameQ = QString::fromUtf8(srcName);
        QString perNameQ = QString::fromUtf8(perName);
        query.bindValue(":srcName", srcNameQ);
        query.bindValue(":perName", perNameQ);

        // 打印绑定的参数值，验证是否绑定成功
        qDebug() << "绑定的srcName：" << query.boundValue(":srcName").toString();
        qDebug() << "绑定的perName：" << query.boundValue(":perName").toString();
        qDebug() << "执行SQL：" << query.lastQuery();

        // 3. 执行并校验SQL
        if(query.exec())
        {
            qDebug() << "好友关系查询执行成功";
            if(query.next())
            {
                res = 0;
                qDebug() << "结果：已为好友，res=" << res;
            }
            else
            {
                qDebug() << "结果：非好友，查询对方用户信息";
                // 关键修复3：用户查询也改为单行 + 转UTF8
                query.clear();
                query.prepare("select name,online from tb_user where name=:name");
                query.bindValue(":name", perNameQ);
                qDebug() << "用户查询绑定的perName：" << query.boundValue(":name").toString();

                if(query.exec())
                {
                    qDebug() << "用户信息查询执行成功";
                    if(query.next())
                    {
                        int online = query.value(1).toInt();
                        qDebug() << "对方在线状态：" << online;
                        if(online == 1)
                        {
                            res = 1;
                            qDebug() << "结果：对方在线，res=" << res;
                        }
                        else
                        {
                            res = 2;
                            qDebug() << "结果：对方离线，res=" << res;
                        }
                    }
                    else
                    {
                        res = 3;
                        qDebug() << "结果：对方不存在，res=" << res;
                    }
                }
                else
                {
                    qDebug() << "用户信息查询失败：" << query.lastError().text();
                }
            }
        }
        else
        {
            qDebug() << "好友关系查询失败：" << query.lastError().text();
        }
        helper->destoryConnect();
        qDebug() << "数据库连接已关闭";
    }
    else
    {
        qDebug() << "错误：数据库连接失败";
        helper->destoryConnect();
    }

    qDebug() << "最终返回值：" << res;
    return res;
}

int MyTcpSocket::handleAddFriendAgree(const char *srcName, const char *perName)
{
    int res = -1;
    // 1. 校验参数
    if(NULL == srcName || NULL == perName || strlen(srcName) == 0 || strlen(perName) == 0)
    {
        qDebug() << "错误：srcName或perName为空";
        return res;
    }

    DBHelper *helper = DBHelper::getInstance();
    if(helper->createConnect())
    {
       QSqlQuery query;
       query.prepare("insert into tb_friend(id,friendid) values("
                     "(select id from tb_user where name=:name1),(select id from tb_user where name=:name2))");
       query.bindValue(":name1",srcName);
       query.bindValue(":name2",perName);

       qDebug() << query.lastQuery();
        // 3. 执行并校验SQL
        if(query.exec())
        {
            res = 1;
        }
     }
    else
    {
        qDebug() << "错误：数据库连接失败";
        helper->destoryConnect();
    }

    qDebug() << "最终返回值：" << res;
    return res;
}

QStringList MyTcpSocket::handleOnlineFriend(const char *name)
{
    QStringList result;
    result.clear();

    // 1. 空参数校验：避免传入 NULL/空字符串
    if (name == NULL || strlen(name) == 0) {
        qDebug() << "handleOnlineFriend: 用户名参数为空";
        return result;
    }
    QString userName = QString::fromUtf8(name); // 转UTF8，兼容中文

    DBHelper *helper = DBHelper::getInstance();
    if (helper == NULL) { // 校验 DBHelper 单例是否创建成功
        qDebug() << "handleOnlineFriend: 获取 DBHelper 单例失败";
        return result;
    }

    // 2. 校验数据库连接
    if (helper->createConnect()) {
        QSqlQuery query;

        // ========== 第一个查询：查「我加的好友」中在线的 ==========
        QString sql1 = R"(
            SELECT name FROM tb_user
            WHERE
            id IN (SELECT friendid FROM tb_friend WHERE id=(SELECT id FROM tb_user WHERE name=:name))
            AND online=1
        )";
        query.clear();
        query.prepare(sql1);
        query.bindValue(":name", userName); // 绑定转码后的用户名
        qDebug() << "执行 SQL1：" << query.lastQuery();

        if (query.exec()) {
            while (query.next()) {
                result.append(query.value(0).toString().trimmed()); // 去空格
            }
        } else {
            qDebug() << "SQL1 执行失败：" << query.lastError().text();
        }

        // ========== 第二个查询：查「加我的好友」中在线的 ==========
        // 修复语法错误：移除多余的 )，补充空格
        QString sql2 = R"(
            SELECT name FROM tb_user
            WHERE
            id IN (SELECT id FROM tb_friend WHERE friendid=(SELECT id FROM tb_user WHERE name=:name))
            AND online=1
        )";
        query.clear(); // 清空原有查询，避免参数残留
        query.prepare(sql2);
        query.bindValue(":name", userName);
        qDebug() << "执行 SQL2：" << query.lastQuery();

        if (query.exec()) {
            while (query.next()) {
                result.append(query.value(0).toString().trimmed());
            }
        } else {
            qDebug() << "SQL2 执行失败：" << query.lastError().text();
        }

        // 3. 去重：避免互为好友时重复添加
        result.removeDuplicates();
        helper->destoryConnect();
    } else {
        qDebug() << "handleOnlineFriend: 数据库连接失败";
        // 连接失败时也需关闭（避免资源泄漏）
        helper->destoryConnect();
    }

    qDebug() << "handleOnlineFriend: 在线好友列表：" << result;
    return result;
}

int MyTcpSocket::handledDeleteFriend(const char *srcName, const char *perName)
{
    int res = -1;
    // 1. 校验参数
    if(NULL == srcName || NULL == perName || strlen(srcName) == 0 || strlen(perName) == 0)
    {
        qDebug() << "错误：srcName或perName为空";
        return res;
    }

    DBHelper *helper = DBHelper::getInstance();
    if(helper->createConnect())
    {
       QSqlQuery query;
       query.prepare("delete from tb_friend where "
                     "(id=(select id from tb_user where name=:name1) and friendid=(select id from tb_user where name=:name2))"
                   "or (id=(select id from tb_user where name=:name2) and friendid=(select id from tb_user where name=:name1))");
       query.bindValue(":name1",srcName);
       query.bindValue(":name2",perName);

       qDebug() << query.lastQuery();
        // 3. 执行并校验SQL
        if(query.exec())
        {
            res = 1;
        }
     }
    else
    {
        qDebug() << "错误：数据库连接失败";
        helper->destoryConnect();
    }

    qDebug() << "最终返回值：" << res;
    return res;
}

bool MyTcpSocket::deleteDir(QString path)
{
    if(path.isEmpty())
        return false;
    QDir dir(path);

    if(!dir.exists())
        return true;

    dir.setFilter(QDir::AllEntries|QDir::NoDotAndDotDot);
    QFileInfoList fileList = dir.entryInfoList();
    foreach (QFileInfo file,fileList) {
       if(file.isFile())
           file.dir().remove(file.fileName());
       else
           deleteDir(file.absoluteFilePath());
    }

    return dir.rmdir(dir.absolutePath());
}

bool MyTcpSocket::handleSaveFileInfo(const char *filepath, const char *md5)
{
    bool res = false;

    if(NULL == filepath || NULL == md5)
        return false;

    DBHelper *helper = DBHelper::getInstance();
    if(helper->createConnect())
    {
        QSqlQuery query;
        query.prepare("insert into tb_file(filename,md5) values(:filename,:md5)");
        query.bindValue(":filename",filepath);
        query.bindValue(":md5",md5);
        res = query.exec();
        if(!res)
        {
            const QSqlError &error = query.lastError();
            qDebug() << error.text();
        }
    }
    helper->destoryConnect();

    return res;
}

bool MyTcpSocket::handleFileIsExited(char *fileName, const char *md5)
{
    bool res = false;


    if(NULL == fileName || NULL == md5)
        return false;

    DBHelper *helper = DBHelper::getInstance();
    if(helper->createConnect())
    {
        QSqlQuery query;
        query.prepare("select filename,md5 from tb_file where md5=:md5");
        query.bindValue(":md5",md5);
        if(query.exec())
        {
            if(query.next())
            {
                QString strfileName = query.value(0).toString();
                QString md5 = query.value(1).toString();

                res = true;
                strcpy(fileName,strfileName.toStdString().c_str());
            }
            else
            {
                res = false;
            }
        }
        else
        {
            const QSqlError &error = query.lastError();
            qDebug() << error.text();
        }
    }
    helper->destoryConnect();

    return res;
}

void MyTcpSocket::sendDownloadFileContent(qint64 offset)
{
    QFile file(m_downLoadFilepath);
    char buff[4096] = {0};
    PDU *pdu = (PDU*)buff;
    pdu->usPDUType = ENUM_MSG_TYPE_DOWNLOAD_FILE_CONTENT_REPONSE; //?
    if(file.open(QIODevice::ReadOnly))
    {
        file.seek(offset);
        int ret = file.read((char *)pdu->usMsg,4096-sizeof(PDU));
        pdu->usMsgLen = ret;
        pdu->usPDULen = ret+sizeof(PDU);
        this->write(buff,pdu->usPDULen);
    }
    else
    {
        sprintf(pdu->usData,"%d",-1);
        pdu->usMsgLen = 0;
        pdu->usPDULen = sizeof (PDU);
        this->write(buff,pdu->usPDULen);
    }
}

bool MyTcpSocket::copyDir(QString srcDir, QString desDir)
{
    qDebug() << "copyQir";
    QDir dir;
    dir.mkdir(desDir);

    dir.setPath(srcDir);
    dir.setFilter(QDir::AllEntries|QDir::NoDotAndDotDot|QDir::System);
    QFileInfoList fileInfoList = dir.entryInfoList();

    QString srcTmp,desTmp;

    for(int i = 0;i < fileInfoList.size();i++)
    {
        qDebug() << fileInfoList[i].fileName();
        if(fileInfoList[i].isDir())
        {
            srcTmp = srcDir + "/" + fileInfoList[i].fileName();
            desTmp = desDir + "/" + fileInfoList[i].fileName();
            copyDir(srcTmp,desTmp);
        }
        else
        {
            srcTmp = srcDir + "/" + fileInfoList[i].fileName();
            desTmp = desDir + "/" + fileInfoList[i].fileName();
            QFile file(srcTmp);
            QString fileName = file.symLinkTarget();
            QFile fileTrue(fileName);
            fileTrue.link(desTmp);
        }
    }
    return true;
}

bool MyTcpSocket::handleCreateFileLink(QString filpath, QString link, QString createTime, int timeout)
{
    bool res = false;

    if (filpath.isEmpty() || link.isEmpty() || createTime.isEmpty() || timeout < 0)
        return res;

    DBHelper *helper = DBHelper::getInstance();
    if (helper->createConnect())
    {
        QSqlQuery query;
        query.prepare("insert into tb_sharelink(filepath,link,time,timeout) "
                      "values(:filepath,:link,:time,:timeout)");
        query.bindValue(":filepath", filpath);
        query.bindValue(":link", link);
        query.bindValue(":time", createTime);
        query.bindValue(":timeout", timeout);

        if (query.exec())
        {
            res = true;
        }
        else
        {
            const QSqlError &error = query.lastError();
            qDebug() << error.text();
        }
    }
    helper->destoryConnect();

    return res;
}

int MyTcpSocket::handleGetFileFromLink(QString link, char *filePath)
{
    int res = -1;
    if (link.isEmpty() || filePath == NULL)
        return res;

    DBHelper *helper = DBHelper::getInstance();
    if (helper->createConnect())
    {
        QSqlQuery query;
        query.prepare("select filepath,time,timeout from tb_sharelink where link=:link");
        query.bindValue(":link", link);

        if (query.exec())
        {
            if (query.next())
            {
                QString filepath = query.value(0).toString();
                QString createtime = query.value(1).toString();
                int timeout = query.value(2).toInt();

                QDateTime currentTime = QDateTime::currentDateTime();
                QDateTime cTime = QDateTime::fromString(createtime, "yyyy-MM-dd hh:mm:ss");

                if (cTime.secsTo(currentTime) > (timeout * 24 * 3600))
                {
                    // 链接已经失效
                    res = -3;
                }
                else
                {
                    // 链接有效
                    QByteArray ba = filepath.toLocal8Bit();
                    strcpy(filePath, ba.constData());
                    res = 0;
                }
            }
            else
            {
                res = -2;
            }
        }
        else
        {
            const QSqlError &error = query.lastError();
            qDebug() << "sqlerror:" << error.text();
        }
    }
    helper->destoryConnect();

    return res;
}

//新的
bool MyTcpSocket::createWindowsShortcut(const QString &targetPath, const QString &shortcutPath)
{
#ifdef Q_OS_WIN
    HRESULT hrInit = CoInitialize(nullptr);
    bool needUninit = SUCCEEDED(hrInit);

    IShellLinkW *pShellLink = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IShellLinkW, reinterpret_cast<void **>(&pShellLink));
    if (FAILED(hr) || pShellLink == nullptr)
    {
        qDebug() << "create shortcut failed, CoCreateInstance error:" << hr;
        if (needUninit)
        {
            CoUninitialize();
        }
        return false;
    }

    QString absTargetPath = QFileInfo(targetPath).absoluteFilePath();
    QString absShortcutPath = QFileInfo(shortcutPath).absoluteFilePath();
    QString workDir = QFileInfo(absTargetPath).absolutePath();

    pShellLink->SetPath(reinterpret_cast<LPCWSTR>(absTargetPath.utf16()));
    pShellLink->SetWorkingDirectory(reinterpret_cast<LPCWSTR>(workDir.utf16()));

    IPersistFile *pPersistFile = nullptr;
    hr = pShellLink->QueryInterface(IID_IPersistFile, reinterpret_cast<void **>(&pPersistFile));
    if (FAILED(hr) || pPersistFile == nullptr)
    {
        qDebug() << "create shortcut failed, QueryInterface error:" << hr;
        pShellLink->Release();
        if (needUninit)
        {
            CoUninitialize();
        }
        return false;
    }

    hr = pPersistFile->Save(reinterpret_cast<LPCWSTR>(absShortcutPath.utf16()), TRUE);

    pPersistFile->Release();
    pShellLink->Release();

    if (needUninit)
    {
        CoUninitialize();
    }

    if (FAILED(hr))
    {
        qDebug() << "create shortcut failed, Save error:" << hr;
        return false;
    }

    return true;
#else
    Q_UNUSED(targetPath);
    Q_UNUSED(shortcutPath);
    return false;
#endif
}

QString MyTcpSocket::resolveWindowsShortcut(const QString &shortcutPath)
{
#ifdef Q_OS_WIN
    HRESULT hrInit = CoInitialize(nullptr);
    bool needUninit = SUCCEEDED(hrInit);

    IShellLinkW *pShellLink = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IShellLinkW, reinterpret_cast<void **>(&pShellLink));
    if (FAILED(hr) || pShellLink == nullptr)
    {
        qDebug() << "resolve shortcut failed, CoCreateInstance error:" << hr;
        if (needUninit)
        {
            CoUninitialize();
        }
        return QString();
    }

    IPersistFile *pPersistFile = nullptr;
    hr = pShellLink->QueryInterface(IID_IPersistFile, reinterpret_cast<void **>(&pPersistFile));
    if (FAILED(hr) || pPersistFile == nullptr)
    {
        qDebug() << "resolve shortcut failed, QueryInterface error:" << hr;
        pShellLink->Release();
        if (needUninit)
        {
            CoUninitialize();
        }
        return QString();
    }

    QString absShortcutPath = QFileInfo(shortcutPath).absoluteFilePath();
    hr = pPersistFile->Load(reinterpret_cast<LPCWSTR>(absShortcutPath.utf16()), STGM_READ);
    if (FAILED(hr))
    {
        qDebug() << "resolve shortcut failed, Load error:" << hr;
        pPersistFile->Release();
        pShellLink->Release();
        if (needUninit)
        {
            CoUninitialize();
        }
        return QString();
    }

    WCHAR szTarget[MAX_PATH] = {0};
    WIN32_FIND_DATAW wfd;
    hr = pShellLink->GetPath(szTarget, MAX_PATH, &wfd, 0);

    QString ret;
    if (SUCCEEDED(hr))
    {
        ret = QString::fromWCharArray(szTarget);
    }

    pPersistFile->Release();
    pShellLink->Release();

    if (needUninit)
    {
        CoUninitialize();
    }

    return ret;
#else
    Q_UNUSED(shortcutPath);
    return QString();
#endif
}

bool MyTcpSocket::isShortcutFile(const QFileInfo &fileInfo)
{
    return fileInfo.isFile() && fileInfo.suffix().toLower() == "lnk";
}

QString MyTcpSocket::resolveEntryPath(const QString &dirPath, const QString &displayName)
{
    QDir dir(dirPath);

    QString normalPath = dir.filePath(displayName);
    if (QFileInfo::exists(normalPath)) {
        return QDir::cleanPath(normalPath);
    }

#ifdef Q_OS_WIN
    QString lnkPath = dir.filePath(displayName + ".lnk");
    if (QFileInfo::exists(lnkPath)) {
        return QDir::cleanPath(lnkPath);
    }
#endif

    return QString();
}

QString MyTcpSocket::actualNameFromDisplayName(const QString &dirPath, const QString &displayName)
{
    QString realPath = resolveEntryPath(dirPath, displayName);
    if (realPath.isEmpty()) {
        return QString();
    }

    return QFileInfo(realPath).fileName();
}

QString MyTcpSocket::displayFileNameForClient(const QFileInfo &fileInfo)
{
    QString name = fileInfo.fileName();
    if (isShortcutFile(fileInfo))
    {
        if (name.toLower().endsWith(".lnk"))
        {
            name.chop(4);
        }
    }
    return name;
}

void MyTcpSocket::recvMsg()
{
    if(m_uploading)
    {
        //原先位置

        QByteArray buff = this->readAll();
        m_uploadFile.write(buff);
        m_uploadFileRecved += buff.size();

        if(m_uploadFileRecved >= m_uploadFileSize)
        {
            PDU *respdu = mkPDU(0);
            respdu->usPDUType = ENUM_MSG_TYPE_UPLOADE_FILE_REPONSE;//移动了

            //文件上传完成
            m_uploadFile.close();
            m_uploading = false;

            //对服务端接受到的文件进行md5校验
            m_uploadFile.open(QFile::ReadOnly);
            QByteArray array = m_uploadFile.readAll();
            m_uploadFile.close();
            QByteArray md5_array = QCryptographicHash::hash(array,QCryptographicHash::Md5);
            QString strMd5 = md5_array.toHex().constData();
            qDebug() << strMd5;

            //如果客户端发送的md5值和服务端自己计算的md5相同，则认为上传成功
            if(strMd5 == m_uploadFileMd5)
            {
                //把文件信息存储到数据库表中
                QString fileName = m_uploadFile.fileName();
                int index = fileName.lastIndexOf("/");
                fileName.remove(0,index+1);
                bool res = handleSaveFileInfo(fileName.toStdString().c_str(),strMd5.toStdString().c_str());

                //发送上传完成消息
                //if(res)
                //{
                //    //在用户目录下创建链接文件指向file目录下的真实文件
                //    QString linkFilePath = m_curDirPath+"/"+fileName;
                //    m_uploadFile.link(linkFilePath);
                //    strcpy(respdu->usData,UPLOAD_FILE_COMPLETE);
                //}
                if(res)  //更新
                {
                    // 在用户目录下创建快捷方式，指向 ./file 目录下真实文件的绝对路径
                    QString realFilePath = QFileInfo(m_uploadFile.fileName()).absoluteFilePath();
                    QString shortcutFilePath = m_curDirPath + "/" + fileName + ".lnk";

                    bool ok = createWindowsShortcut(realFilePath, shortcutFilePath);
                    if(ok)
                    {
                        strcpy(respdu->usData, UPLOAD_FILE_COMPLETE);
                    }
                    else
                    {
                        strcpy(respdu->usData, UPLOAD_FILE_FAILE);
                    }
                }
                else
                {
                    strcpy(respdu->usData, UPLOAD_FILE_FAILE);
                }
            }
            else
            {
                strcpy(respdu->usData,UPLOAD_FILE_CHECK_FAILD);
                m_uploadFile.remove(); //？
            }

            this->write((char *)respdu,respdu->usPDULen);
            free(respdu);
            respdu = NULL;
        }
        return;
    }

    qDebug() << "new data" << this->bytesAvailable();
    uint pduLen = 0;
    // 第一步：读取协议包总长度（这部分是对的）
    qint64 readLen1 = this->read((char *) &pduLen, sizeof(uint));
    // 增加读取长度校验：确保成功读取4字节
    if (readLen1 != sizeof(uint)) {
        qDebug() << "读取PDU长度失败，实际读取：" << readLen1;
        return;
    }

    // 第二步：计算负载长度，调用mkPDU分配内存（逻辑匹配mkPDU的设计）
    int msg_len = pduLen - sizeof(PDU);
    PDU *pdu = mkPDU(msg_len);
    if (NULL == pdu) {
        qDebug() << "分配PDU内存失败";
        return;
    }
    pdu->usPDULen = pduLen;

    // 第三步：修复指针偏移——转为char*后按字节偏移，跳过usPDULen字段
    // 读取剩余数据：总长度 - 已读取的4字节（usPDULen）
    qint64 readLen2 = this->read((char*)pdu + sizeof(uint), pduLen - sizeof(uint));
    // 增加读取校验：确保剩余数据全部读取
    if (readLen2 != (pduLen - sizeof(uint))) {
        qDebug() << "读取PDU数据失败，预期读取：" << (pduLen - sizeof(uint)) << "实际读取：" << readLen2;
        free(pdu);
        pdu = NULL;
        return;
    }

    // 根据消息类型,处理不同的业务
    switch(pdu->usPDUType)
    {
    case ENUM_MSG_TYPE_REGIST_REQUEST:
    {
        char name[32] = {0},passwd[32] = {0};
        strncpy(name,pdu->usData,32);
        strncpy(passwd,pdu->usData+32,32);

        qDebug() << name << passwd << pdu->usPDUType;

        bool res = handleUserRegist(name,passwd);
        PDU * respdu = mkPDU(0);
        respdu->usPDUType = ENUM_MSG_TYPE_REGIST_REPOWSE;
        if(res)
        {
            //注册成功
            strcpy(respdu->usData,USER_REGIST_OK);

            //为用户创建根目录
            QDir dir;
            dir.mkdir(QString("./%1").arg(name));
        }
        else
        {       //注册失败
            strcpy(respdu->usData,USER_REGIST_FAILD);
        }

        this->write((char *)respdu,respdu->usPDULen);

        free(respdu);
        respdu = NULL;
        break;
    }
    case ENUM_MSG_TYPE_LOGIN_REQUEST:
    {
        char name[32] = {0},passwd[32] = {0};
        strncpy(name,pdu->usData,32);
        strncpy(passwd,pdu->usData+32,32);

        qDebug() << "login()" << name << passwd;

        PDU * respdu = mkPDU(0);
        respdu->usPDUType = ENUM_MSG_TYPE_LOGIN_REPONSE;
        int res = handleUserLogin(name,passwd);
        if(res == 0)
        {
            strcpy(respdu->usData,USER_LOGIN_OK);
        }
        else if(res == 1)
        {
            strcpy(respdu->usData,USER_LOGIN_FAILD_1);
        }
        else if(res == 2)
        {
            strcpy(respdu->usData,USER_LOGIN_FAILD_2);
        }
        else if(res == 3)
        {
            strcpy(respdu->usData,USER_LOGIN_FAILD_3);
        }

        this->write((char *)respdu, respdu->usPDULen);

        free(respdu);
        respdu = NULL;

        break;
    }
    case ENUM_MSG_TYPE_CANCEL_REQUEST:
    {
        char name[32] = {0},passwd[32] = {0};
        strncpy(name,pdu->usData,32);
        strncpy(passwd,pdu->usData+32,32);

        qDebug() << "cancel:" << name << passwd;

        PDU * respdu = mkPDU(0);
        respdu->usPDUType = ENUM_MSG_TYPE_CANCEL_REPONSE;

        int res = handleUserCancel(name,passwd);
        if(res == 0)
        {
            strcpy(respdu->usData,USER_CANCEL_OK);
        }
        else
        {
            strcpy(respdu->usData,USER_CANCEL_FAILD);
        }

        this->write((char *)respdu, respdu->usPDULen);

        free(respdu);
        respdu = NULL;
        break;
    }
    case ENUM_MSG_TYPE_ALL_ONLINE_REQUEST:
    {
        // 核心：通过 getUserName() 获取当前客户端的用户名（匹配你的头文件方法）
        QString currentUserName = this->getUserName();

        // 调用函数时传入要排除的用户名
        QStringList ret = handleALLonlineUser(currentUserName);

        uint msglen = ret.size()*32;
        PDU *respdu = mkPDU(msglen);

        for(int i = 0;i < ret.size();i++)
        {
            memcpy((char *)(respdu->usMsg)+(i*32)
                   ,ret.at(i).toStdString().c_str()
                   ,ret.at(i).size()<32?ret.at(i).size():32);
        }

        respdu->usPDUType = ENUM_MSG_TYPE_ALL_ONLINE_REPONSE;

        this->write((char *)respdu, respdu->usPDULen);

        free(respdu);
        respdu = NULL;
        break;
    }
    case ENUM_MSG_TYPE_SEARCH_USER_REQUEST:
    {
        int ret = handleSearchUser(pdu->usData);

        PDU *respdu = mkPDU(0);
        respdu->usPDUType = ENUM_MSG_TYPE_SEARCH_USER_REPONSE;

        if(-1 == ret)
        {
            strcpy(respdu->usData,SEARCH_NO_USER);
        }
        else if(1 == ret)
        {
            strcpy(respdu->usData,SEARCH_USER_ONLINE);
        }
        else if(0 == ret)
        {
            strcpy(respdu->usData,SEARCH_USER_OFFLINE);
        }

        this->write((char *)respdu, respdu->usPDULen);
        free(respdu);
        respdu = NULL;
        break;
    }
    case ENUM_MSG_TYPE_ADD_FRIEND_REQUEST:
    {
        char srcName[32] = {0};
        char perName[32] = {0};
        strncpy(srcName,pdu->usData,32);
        strncpy(perName,pdu->usData+32,32);

        int ret = handleAddFriend(srcName,perName);

        qDebug() << srcName << "add" << perName << ret;
        PDU *respdu = mkPDU(0);
        respdu->usPDUType = ENUM_MSG_TYPE_ADD_FRIEND_REPONSE;

        if(-1 == ret)
        {
            strcpy(respdu->usData,UNKNOW_ERROR);
            this->write((char *)respdu, respdu->usPDULen);
        }
        else if(1 == ret)
        {
            //两个不是好友关系,且请求接收方在线
            MyTcpServer::getInstance().sendto(perName,pdu);
            //strcpy(respdu->usData,ADD_FRIEND_EXISTED);
            //this->write((char *)respdu, respdu->usPDULen);
        }
        else if(2 == ret)
        {
            strcpy(respdu->usData,ADD_FRIEND_USER_OFFLINE);
            this->write((char *)respdu, respdu->usPDULen);
        }
        else if(3 == ret)
        {
            strcpy(respdu->usData,ADD_FRIEND_USER_NOEXIST);
            this->write((char *)respdu, respdu->usPDULen);
        }

        free(respdu);
        respdu = NULL;
        break;
    }


    case ENUM_MSG_TYPE_ADD_FRIEND_AGREE:
   {
        char srcName[32] = {0};
        char perName[32] = {0};

        strncpy(srcName,pdu->usData,32);
        strncpy(perName,pdu->usData+32,32);

        int ret = handleAddFriendAgree(srcName,perName);
        if(ret == 1)
        {
            pdu->usPDUType = ENUM_MSG_TYPE_ADD_FRIEND_AGREE;
            MyTcpServer::getInstance().sendto(srcName,pdu);
        }
        else
        {
            PDU * respdu = mkPDU(0);
            respdu->usPDUType = ENUM_MSG_TYPE_ADD_FRIEND_REPONSE;
            strcpy(respdu->usData,UNKNOW_ERROR);
            this->write((char *)respdu,respdu->usPDULen);
            free(respdu);
            respdu = NULL;
        }

        break;
   }

    case ENUM_MSG_TYPE_ADD_FRIEND_REFUSE:
    {
        char srcName[32] = {0};
        char perName[32] = {0};

        strncpy(srcName,pdu->usData,32);
        strncpy(perName,pdu->usData+32,32);

        qDebug() << perName << "refuse add" << srcName;

        MyTcpServer::getInstance().sendto(srcName,pdu);
        break;
    }
    case ENUM_MSG_TYPE_ONLINE_FRIEND_REQUEST:
    {
        // 调用函数时传入要排除的用户名
        QStringList ret = handleOnlineFriend(pdu->usData);

        uint msglen = ret.size()*32;
        PDU *respdu = mkPDU(msglen);

        for(int i = 0;i < ret.size();i++)
        {
            memcpy((char *)(respdu->usMsg)+(i*32)
                   ,ret.at(i).toStdString().c_str()
                   ,ret.at(i).size()<32?ret.at(i).size():32);
        }

        respdu->usPDUType = ENUM_MSG_TYPE_ONLINE_FRIEND_REPONSE;

        this->write((char *)respdu, respdu->usPDULen);

        free(respdu);
        respdu = NULL;
        break;
    }
    case ENUM_MSG_TYPE_DELETE_FRIEND_REQUEST:
    {
        char srcName[32] = {0};
        char perName[32] = {0};
        strncpy(srcName,pdu->usData,32);
        strncpy(perName,pdu->usData+32,32);

        int ret = handledDeleteFriend(srcName,perName);


        PDU *respdu = mkPDU(0);
        respdu->usPDUType = ENUM_MSG_TYPE_DELETE_FRIEND_REPONSE;

        if(1 == ret)
        {
            strcpy(respdu->usData,DELETE_FRIEND_OK);
        }
        else
        {
            strcpy(respdu->usData,UNKNOW_ERROR);
        }

        this->write((char *)respdu, respdu->usPDULen);

        free(respdu);
        respdu = NULL;
        break;
    }
    case ENUM_MSG_TYPE_SEND_MSG_REQUEST:
    {
        // 活动消息的发送者
        char srcName[32] = {0}; //请求的发起者
        strncpy(srcName,pdu->usData,32);

        //群发好友的个数
        uint friendCount = 0;
        memcpy(&friendCount,pdu->usData+32,sizeof(uint));

        qDebug() << srcName << "friendCount" << friendCount;

        //获得发送的msg消息
        QString strmsg = (char*)(pdu->usMsg)+(friendCount*32);

        qDebug() << "strmsg" << strmsg;

        //根据msg消息的长度申请空间
        PDU * msgpdu = mkPDU(strmsg.size() + 1);
        msgpdu->usPDUType = ENUM_MSG_TYPE_SEND_MSG_REQUEST;

        //将msg拷贝到新申请的空间内
        strncpy((char *)msgpdu->usMsg,strmsg.toStdString().c_str(),strmsg.size());

        //循环向好友转发
        for(int i = 0;i < friendCount;i++)
        {
            //获得好友用户名
            char perName[32] = {0};
            strncpy(perName, (char *)(pdu->usMsg)+(i*32),32);
            qDebug() << perName;

            //将消息的发送者拷贝到pdu中
            memset(msgpdu->usData, 0, sizeof(msgpdu->usData));
            strncpy(msgpdu->usData,srcName,32);

            //根据好友用户名进行转发
            MyTcpServer::getInstance().sendto(perName,pdu);
        }

        free(msgpdu);
        msgpdu = NULL;
        break;
    }
    case ENUM_MSG_TYPE_CREATE_DIR_REQUEST:
    {
        QString strCurPath = (char *)pdu->usMsg;
        qDebug() << "strCurPath" << strCurPath;

        QDir dir;
        PDU *respdu = mkPDU(0);
        respdu->usPDUType = ENUM_MSG_TYPE_CREATE_DIR_REPONSE;
        bool ret = dir.exists(strCurPath);
        if(ret)
        {
            QString newDirName = pdu->usData;
            QString newPath = strCurPath + "/" + newDirName;
            ret = dir.exists(newPath);
            if(ret) //有同名文件夹
            {
                strcpy(respdu->usData,CREATE_DIR_EXISTED);
            }
            else//没有同名文件夹,创建新的文件夹
            {
                dir.mkdir(newPath);
                strcpy(respdu->usData,CREATE_DIR_OK);
            }
        }
        else //当前目录不存在
        {
            strcpy(respdu->usData,CREATE_DIR_NOTEXISTED);
        }

        this->write((char *)respdu,respdu->usPDULen);

        free(respdu);
        respdu = NULL;

        break;
    }
    //case ENUM_MSG_TYPE_FLUSH_FILE_REQUEST:
    //{
    //    QString strCurPath = (char *)pdu->usMsg;
    //    qDebug() << "flush strCurPath" << strCurPath;
    //
    //    //获得当前路径所有的文件
    //    QDir dir(strCurPath);
    //    dir.setFilter(QDir::AllEntries|QDir::NoDotAndDotDot|QDir::NoSymLinks);//?
    //    QFileInfoList fileInfoList = dir.entryInfoList();
    //
    //    //将所有文件的名字和文件的类型发送给客户端
    //    PDU *respdu = mkPDU(fileInfoList.size()*sizeof(FileInfo));
    //    respdu->usPDUType =ENUM_MSG_TYPE_FLUSH_FILE_REPONSE;
    //
    //    FileInfo *finfo = NULL;
    //    for(int i = 0;i < fileInfoList.size();i++)
    //    {
    //        finfo =((FileInfo *)respdu->usMsg) + i;
    //        strncpy(finfo->fileName,fileInfoList.at(i).fileName().toStdString().c_str(),64);
    //        if(fileInfoList.at(i).isDir())
    //        {
    //            finfo->fileType = 0;
    //        }
    //        else
    //        {
    //            finfo->fileType = 1;
    //        }
    //        qDebug() << finfo->fileName << finfo->fileType;
    //    }
    //
    //    this->write((char *)respdu,respdu->usPDULen);
    //    free(respdu);
    //    respdu = NULL;
    //    break;
    //}
    case ENUM_MSG_TYPE_FLUSH_FILE_REQUEST:
    {
        QString strCurPath = (char *)pdu->usMsg;
        qDebug() << "flush strCurPath" << strCurPath;

        // 获得当前路径所有的文件
        QDir dir(strCurPath);
        dir.setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);
        QFileInfoList fileInfoList = dir.entryInfoList();

        // 将所有文件的名字和文件的类型发送给客户端
        PDU *respdu = mkPDU(fileInfoList.size() * sizeof(FileInfo));
        respdu->usPDUType = ENUM_MSG_TYPE_FLUSH_FILE_REPONSE;

        FileInfo *finfo = NULL;
        for(int i = 0; i < fileInfoList.size(); i++)
        {
            QFileInfo fileInfo = fileInfoList.at(i);
            finfo = ((FileInfo *)respdu->usMsg) + i;

            QString displayName = displayFileNameForClient(fileInfo);
            QByteArray nameArray = displayName.toStdString().c_str();
            memset(finfo->fileName, 0, 64);
            strncpy(finfo->fileName, nameArray.constData(), 63);

            if(fileInfo.isDir())
            {
                finfo->fileType = 0;
            }
            else
            {
                finfo->fileType = 1;
            }

            qDebug() << finfo->fileName << finfo->fileType;
        }

        this->write((char *)respdu, respdu->usPDULen);
        free(respdu);
        respdu = NULL;
        break;
    }
    case ENUM_MSG_TYPE_DELETE_FILE_REQUEST:
    {
        QString strCurPath = (char *)pdu->usMsg;
        qDebug() << "strCurPath" << strCurPath;

        QString deleteDirName = pdu->usData;

        QString newPath = strCurPath + "/" +deleteDirName;

        QFileInfo fileInfo(newPath);

        bool ret = false;


        if(fileInfo.isDir())
        {
            ret = deleteDir(newPath);//删除路径
        }
        else
        {
            //不是一个文件夹
            //ret = false;
            ret = fileInfo.dir().remove(fileInfo.absoluteFilePath());
        }
        PDU *respdu = mkPDU(0);
        respdu->usPDUType = ENUM_MSG_TYPE_DELETE_FILE_REPONSE;
        if(ret)
        {
            strcpy(respdu->usData,DELETE_DIR_OK);
        }
        else
        {
            strcpy(respdu->usData,DELETE_NOT_DIR);
        }

        this->write((char *)respdu,respdu->usPDULen);
        free(respdu);
        respdu = NULL;

        break;
    }

    case ENUM_MSG_TYPE_ENTER_FILE_REQUEST:
    {
        QString strCurPath = (char *)pdu->usMsg;
        qDebug() << "strCurPath" << strCurPath;

        QString dirName = pdu->usData;

        QString realPath = resolveEntryPath(strCurPath, dirName);

        QFileInfo fileInfo(realPath);

        PDU *respdu = mkPDU(0);
        respdu->usPDUType = ENUM_MSG_TYPE_ENTER_FILE_REPONSE;

        if (realPath.isEmpty()) {
            strcpy(respdu->usData, ENTER_DIR_NOT_DIR);
        } else {
    #ifdef Q_OS_WIN
            if (isShortcutFile(fileInfo)) {
                QString targetPath = resolveWindowsShortcut(realPath);
                QFileInfo targetInfo(targetPath);
                if (!targetPath.isEmpty() && targetInfo.exists() && targetInfo.isDir()) {
                    strcpy(respdu->usData, ENTER_DIR_IS_DIR);
                } else {
                    strcpy(respdu->usData, ENTER_DIR_NOT_DIR);
                }
            } else
    #endif
            {
                if (fileInfo.isDir()) {
                    strcpy(respdu->usData, ENTER_DIR_IS_DIR);
                } else {
                    strcpy(respdu->usData, ENTER_DIR_NOT_DIR);
                }
            }
        }

        this->write((char *)respdu, respdu->usPDULen);
        free(respdu);
        respdu = NULL;

        break;
    }
    case ENUM_MSG_TYPE_RENAME_FILE_REQUEST:
    {
        char oldName[32] = {0};
        char newName[32] = {0};

        strncpy(oldName, pdu->usData, 31);
        oldName[31] = '\0';
        strncpy(newName, pdu->usData + 32, 31);
        newName[31] = '\0';

        QString strCurDir = QString("%1").arg((char *)pdu->usMsg);
        strCurDir = QDir::cleanPath(strCurDir);

        QString oldDisplayName = QString::fromLocal8Bit(oldName);
        QString newDisplayName = QString::fromLocal8Bit(newName);

        QString oldPath = resolveEntryPath(strCurDir, oldDisplayName);

        bool ret = false;
        QDir dir;

        if (!oldPath.isEmpty()) {
            QFileInfo oldInfo(oldPath);

    #ifdef Q_OS_WIN
            QString newActualName;
            if (isShortcutFile(oldInfo)) {
                newActualName = newDisplayName + ".lnk";
            } else {
                newActualName = newDisplayName;
            }
    #else
            QString newActualName = newDisplayName;
    #endif

            QString newPath = QDir(strCurDir).filePath(newActualName);

            if (QFileInfo::exists(oldPath) && !QFileInfo::exists(newPath)) {
                ret = dir.rename(oldPath, newPath);
            } else {
                if (!QFileInfo::exists(oldPath)) qDebug() << "oldPath not exist:" << oldPath;
                if (QFileInfo::exists(newPath)) qDebug() << "newPath already exist:" << newPath;
            }
        } else {
            qDebug() << "rename target not found:" << oldDisplayName;
        }

        PDU *respdu = mkPDU(0);
        respdu->usPDUType = ENUM_MSG_TYPE_RENAME_FILE_REPONSE;
        if (ret) {
            strcpy(respdu->usData, RENAME_OK);
        } else {
            strcpy(respdu->usData, RENAME_ERROR);
        }

        this->write((char *)respdu, respdu->usPDULen);
        free(respdu);
        respdu = NULL;

        break;
    }
    case ENUM_MSG_TYPE_UPLOADE_FILE_REQUEST:
    {
        char fileName[48] = {0};
        qint64 fileSize = 0;
        sscanf(pdu->usData,"%s %lld",fileName,&fileSize);
        qDebug() << "upload file" << fileName << fileSize;



        //sscanf((char*)pdu->usMsg,"%s:%s",curDir,md5);
        QString strmsg = (char *)pdu->usMsg;
        QStringList strList = strmsg.split(":");
        QString strCurDir = strList.at(0);
        QString md5 = strList.at(1);

        //拼接文件路径
        //QString filePath = QString("%1/%2").arg(strCurDir).arg(fileName);
        QString filePath = QString("%1/%2").arg("./file").arg(fileName);

        m_uploadFile.setFileName(filePath);

        //用户上传文件时,先取数据中查询是否有相同文件
        char queryFileName[128] = {0};
        bool res = handleFileIsExited(queryFileName,md5.toStdString().c_str());
        //if(res)
        //{
        //    //如果数据库中有相同md5值的文件,则直接创建链接文件，客户端无需向服务器发送文件内容
        //    QString linkFilePath = QString("%1/%2").arg(strCurDir).arg(fileName);
        //    m_uploadFile.link(linkFilePath);
        //
        //    PDU * respdu = mkPDU(0);
        //    respdu->usPDUType = ENUM_MSG_TYPE_UPLOADE_FILE_REPONSE;
        //    strcpy(respdu->usData,UPLOAD_FILE_EXITED_OK);
        //    this->write((char *)respdu,respdu->usPDULen);
        //    free(respdu);
        //    respdu = NULL;
        //}
        if(res)
        {
            // 如果数据库中有相同md5值的文件，则直接创建快捷方式，客户端无需发送文件内容
            QString realFilePath = QFileInfo(m_uploadFile.fileName()).absoluteFilePath();
            QString shortcutFilePath = QString("%1/%2.lnk").arg(strCurDir).arg(fileName);

            bool ok = createWindowsShortcut(realFilePath, shortcutFilePath);

            PDU * respdu = mkPDU(0);
            respdu->usPDUType = ENUM_MSG_TYPE_UPLOADE_FILE_REPONSE;

            if(ok)
            {
                strcpy(respdu->usData,UPLOAD_FILE_EXITED_OK);
            }
            else
            {
                strcpy(respdu->usData,UPLOAD_FILE_FAILE);
            }

            this->write((char *)respdu,respdu->usPDULen);
            free(respdu);
            respdu = NULL;
        }
        else
        {
            PDU * respdu = mkPDU(0);
            respdu->usPDUType = ENUM_MSG_TYPE_UPLOADE_FILE_REPONSE;
            //以只读的方式打开文件
            if(m_uploadFile.open(QIODevice::WriteOnly))
            {
                strcpy(respdu->usData,UPLOAD_FILE_OPEN_OK);
                m_uploading = true;
                m_uploadFileSize = fileSize;
                m_uploadFileRecved = 0;
                m_uploadFileMd5 = md5;
                m_curDirPath = strCurDir;
            }
            else
            {
                strcpy(respdu->usData,UPLOAD_FILE_OPEN_ERROR);
            }

            this->write((char *)respdu,respdu->usPDULen);
            free(respdu);
            respdu = NULL;
        }


        break;
    }
    case ENUM_MSG_TYPE_UPLOADE_FILE_CONTENT_REQUEST:
    {
        qDebug() << "recv file content" << pdu->usMsgLen;
        //写入文件
        m_uploadFile.write((char *)pdu->usMsg,pdu->usMsgLen);
        //记录接受文件内容的大小
        m_uploadFileRecved += pdu->usMsgLen;

        qDebug() << "m_uploadFileRecved" << m_uploadFileRecved;

        if(m_uploadFileRecved >= m_uploadFileSize)
        {

            m_uploadFile.close();
            m_uploading = false;

            //md5校验

            m_uploadFile.open(QFile::ReadOnly);
            QByteArray array = m_uploadFile.readAll();
            m_uploadFile.close();
            QByteArray md5_array = QCryptographicHash::hash(array,QCryptographicHash::Md5);
            QString strMd5 = md5_array.toHex().constData();
            qDebug() << strMd5;

            PDU *respdu = mkPDU(0);
            respdu->usPDUType = ENUM_MSG_TYPE_UPLOADE_FILE_REPONSE;

            if(strMd5 == m_uploadFileMd5)
            {
                strcpy(respdu->usData,UPLOAD_FILE_COMPLETE);
            }
            else
            {
                strcpy(respdu->usData,UPLOAD_FILE_CHECK_FAILD);
                m_uploadFile.remove(); //？
            }

            this->write((char *)respdu,respdu->usPDULen);
            free(respdu);
            respdu = NULL;
        }
        else
        {
            PDU *respdu = mkPDU(0);
            respdu->usPDUType = ENUM_MSG_TYPE_UPLOADE_FILE_CONTENT_REPONSE;
            sprintf(respdu->usData,"%lld",m_uploadFileRecved);
            this->write((char *)respdu,respdu->usPDULen);
            free(respdu);
            respdu = NULL;
        }
        break;
    }
    //case ENUM_MSG_TYPE_DOWNLOAD_FILE_REQUEST:
    //{
    //    QString strfileName = pdu->usData;
    //    QString strCurDir = (char *)pdu->usMsg;
    //
    //    QString filePath = strCurDir + "/" + strfileName;
    //
    //    QFileInfo fileInfo(filePath);
    //    if(fileInfo.isDir())
    //    {
    //        PDU *respdu = mkPDU(0);
    //        respdu->usPDUType = ENUM_MSG_TYPE_DOWNLOAD_FILE_REPONSE;
    //        strcpy(respdu->usData,DOWNLOAD_FILE_ISDIR);
    //
    //        this->write((char *)respdu,respdu->usPDULen);
    //        free(respdu);
    //        respdu = NULL;
    //    }
    //    else
    //    {
    //
    //        QFile file(filePath);
    //
    //        QString fileTagePath = file.symLinkTarget();//获取真实文件
    //
    //        qDebug() << "fileTagetPath" << fileTagePath;
    //
    //        QFileInfo fileInfo(fileTagePath);
    //        QString fileName = fileInfo.fileName();
    //        qint64 fileSize = fileInfo.size();
    //
    //        qDebug() << fileName <<fileSize;
    //
    //        //md5校验
    //        QFile theFile(fileTagePath);
    //        theFile.open(QFile::ReadOnly);
    //        QByteArray array = theFile.readAll();
    //        theFile.close();
    //        QByteArray md5_array = QCryptographicHash::hash(array,QCryptographicHash::Md5);
    //        QString strMd5 = md5_array.toHex().constData();
    //        qDebug() << strMd5;
    //
    //        PDU *respdu = mkPDU(strMd5.size()+1);
    //        respdu->usPDUType = ENUM_MSG_TYPE_DOWNLOAD_FILE_REPONSE;
    //        sprintf(respdu->usData,"%s %lld",fileName.toStdString().c_str(),fileSize);
    //        strcpy((char *)respdu->usMsg,strMd5.toStdString().c_str());
    //
    //        this->write((char *)respdu,respdu->usPDULen);
    //        free(respdu);
    //        respdu = NULL;
    //    }
    //    break;
    //}
    case ENUM_MSG_TYPE_DOWNLOAD_FILE_REQUEST:
    {
        QString strfileName = pdu->usData;     // 客户端传来的显示名，例如 xxx.txt
        QString strCurDir = (char *)pdu->usMsg;

        QString filePath = strCurDir + "/" + strfileName;
        QString shortcutPath = strCurDir + "/" + strfileName + ".lnk";

        QFileInfo directInfo(filePath);
        QFileInfo shortcutInfo(shortcutPath);

        // 先判断是不是目录
        if(directInfo.exists() && directInfo.isDir())
        {
            PDU *respdu = mkPDU(0);
            respdu->usPDUType = ENUM_MSG_TYPE_DOWNLOAD_FILE_REPONSE;
            strcpy(respdu->usData, DOWNLOAD_FILE_ISDIR);

            this->write((char *)respdu, respdu->usPDULen);
            free(respdu);
            respdu = NULL;
        }
        else
        {
            QString realFilePath;

            // 优先找快捷方式，因为你的用户目录现在存的是 xxx.lnk
            if(shortcutInfo.exists() && shortcutInfo.isFile())
            {
                realFilePath = resolveWindowsShortcut(shortcutPath);
            }
            else if(directInfo.exists() && directInfo.isFile())
            {
                // 兼容旧数据：如果目录里本来就是真实文件，也允许下载
                realFilePath = filePath;
            }

            QFileInfo realInfo(realFilePath);
            if(realFilePath.isEmpty() || !realInfo.exists() || !realInfo.isFile())
            {
                PDU *respdu = mkPDU(0);
                respdu->usPDUType = ENUM_MSG_TYPE_DOWNLOAD_FILE_REPONSE;
                strcpy(respdu->usData, DOWNLOAD_FILE_FAILD);

                this->write((char *)respdu, respdu->usPDULen);
                free(respdu);
                respdu = NULL;
                break;
            }

            qDebug() << "fileTargetPath" << realFilePath;

            QString fileName = realInfo.fileName();
            qint64 fileSize = realInfo.size();

            qDebug() << fileName << fileSize;

            // 保存真实文件路径，供后续 sendDownloadFileContent 使用
            m_downLoadFilepath = realFilePath;

            // md5校验
            QFile theFile(realFilePath);
            theFile.open(QFile::ReadOnly);
            QByteArray array = theFile.readAll();
            theFile.close();
            QByteArray md5_array = QCryptographicHash::hash(array, QCryptographicHash::Md5);
            QString strMd5 = md5_array.toHex().constData();
            qDebug() << strMd5;

            PDU *respdu = mkPDU(strMd5.size() + 1);
            respdu->usPDUType = ENUM_MSG_TYPE_DOWNLOAD_FILE_REPONSE;
            sprintf(respdu->usData, "%s %lld", fileName.toStdString().c_str(), fileSize);
            strcpy((char *)respdu->usMsg, strMd5.toStdString().c_str());

            this->write((char *)respdu, respdu->usPDULen);
            free(respdu);
            respdu = NULL;
        }
        break;
    }
    case ENUM_MSG_TYPE_DOWNLOAD_FILE_CONTENT_REQUEST:
    {
        qint64 fileOffet = 0;
        sscanf(pdu->usData,"%lld",&fileOffet);
        sendDownloadFileContent(fileOffet);
        break;
    }
    case ENUM_MSG_TYPE_MOVE_FILE_REQUEST:
    {
        char fileName[32] = {0};
        int srcDirLen = 0;
        int desDirLen = 0;
        sscanf(pdu->usData, "%s %d %d", fileName, &srcDirLen, &desDirLen);

        char *strSrcDir = new char[srcDirLen + 1];
        char *strDesDir = new char[desDirLen + 1];
        memset(strSrcDir, 0, srcDirLen + 1);
        memset(strDesDir, 0, desDirLen + 1);

        strncpy(strSrcDir, (char *)pdu->usMsg, srcDirLen);
        strncpy(strDesDir, ((char *)pdu->usMsg) + srcDirLen, desDirLen);

        qDebug() << "ENUM_MSG_TYPE_MOVE_FILE_REQUEST";
        qDebug() << strSrcDir << strDesDir << fileName;

        QString srcDir = QString::fromLocal8Bit(strSrcDir);
        QString desDir = QString::fromLocal8Bit(strDesDir);
        QString displayName = QString::fromLocal8Bit(fileName);

        delete[] strSrcDir;
        delete[] strDesDir;

        QString srcPath = resolveEntryPath(srcDir, displayName);
        bool ret = false;

        if (!srcPath.isEmpty()) {
            QString actualName = QFileInfo(srcPath).fileName();
            QString desPath = QDir(desDir).filePath(actualName);
            ret = QFile::rename(srcPath, desPath);
        }

        PDU *respdu = mkPDU(0);
        respdu->usPDUType = ENUM_MSG_TYPE_MOVE_FILE_REPONSE;
        if (ret)
            strcpy(respdu->usData, MOVE_FILE_OK);
        else
            strcpy(respdu->usData, MOVE_FILE_FAILD);

        this->write((char *)respdu, respdu->usPDULen);
        free(respdu);
        respdu = NULL;

        break;
    }
    case ENUM_MSG_TYPE_GET_ONLINE_FRIEND_REQUEST:
    {
        // 核心：通过 getUserName() 获取当前客户端的用户名（匹配你的头文件方法）
        QString currentUserName = this->getUserName();

        // 调用函数时传入要排除的用户名
        QStringList ret = handleALLonlineUser(currentUserName);

        uint msglen = ret.size()*32;
        PDU *respdu = mkPDU(msglen);

        for(int i = 0;i < ret.size();i++)
        {
            memcpy((char *)(respdu->usMsg)+(i*32)
                   ,ret.at(i).toStdString().c_str()
                   ,ret.at(i).size()<32?ret.at(i).size():32);
        }

        respdu->usPDUType = ENUM_MSG_TYPE_GET_ONLINE_FRIEND_REPONSE;

        this->write((char *)respdu, respdu->usPDULen);

        free(respdu);
        respdu = NULL;
        break;
    }
    case ENUM_MSG_TYPE_SHARE_FILE_REQUEST:
    {
        qDebug() << "ENUM_MSG_TYPE_SHARE_FILE_REQUEST";
        char strName[32] = {0};
        int friendNum = 0;
        sscanf(pdu->usData,"%s %d",strName,&friendNum);
        qDebug() << strName << friendNum;
        QString filePath = ((char *)pdu->usMsg)+(friendNum*32);
        qDebug() << filePath;

        PDU *respdu = mkPDU(filePath.size()+1);
        respdu->usPDUType = ENUM_MSG_TYPE_SHARE_FILE_REQUEST; //?
        strcpy(respdu->usData,strName);
        strcpy((char *)respdu->usMsg,filePath.toStdString().c_str());

        char friendName[32] = {0};
        for(int i = 0; i < friendNum; i++)
        {
            memset(friendName, 0, sizeof(friendName));
            memcpy(friendName, ((char *)pdu->usMsg) + (i * 32), 32);
            MyTcpServer::getInstance().sendto(friendName, respdu);
        }

        free(respdu);
        respdu = NULL;

        respdu = mkPDU(0);
        respdu->usPDUType = ENUM_MSG_TYPE_SHARE_FILE_REPONSE;

        this->write((char *)respdu,respdu->usPDULen);

        free(respdu);
        respdu = NULL;

        break;

    }
    case ENUM_MSG_TYPE_SHARE_FILE_AGREE_REQUEST:
    {
        qDebug() << "ENUM_MSG_TYPE_SHARE_FILE_AGREE_REQUEST";
        QString filePath = (char *)pdu->usMsg;
        QString strName = pdu->usData;

        QFileInfo fileInfo(filePath);

        QString desName = displayFileNameForClient(fileInfo);
        QString desPath = "./" + strName + "/" + desName;

        qDebug() << "share agree filePath =" << filePath;
        qDebug() << "share agree desPath =" << desPath;

        if (fileInfo.isDir()) {
            copyDir(filePath, desPath);
        } else {
    #ifdef Q_OS_WIN
            QString targetPath;
            if (isShortcutFile(fileInfo)) {
                targetPath = resolveWindowsShortcut(filePath);
            } else {
                targetPath = QFileInfo(filePath).absoluteFilePath();
            }

            if (!targetPath.isEmpty()) {
                createWindowsShortcut(QFileInfo(targetPath).absoluteFilePath(), desPath + ".lnk");
            }
    #else
            QFile::copy(filePath, desPath);
    #endif
        }

        break;
    }
    case ENUM_MSG_TYPE_SHARE_FILE_LINK_REQUEST:
    {
        qDebug() << "ENUM_MSG_TYPE_SHARE_FILE_LINK_REQUEST";

        int timeout = 0;
        sscanf(pdu->usData, "%d", &timeout);

        QString logicPath = QString::fromLocal8Bit((char *)pdu->usMsg);
        QFileInfo info(logicPath);
        QString realPath = "file/" + info.fileName();
        QString link = QUuid::createUuid().toString();
        link.remove("{").remove("}");

        QDateTime datetime = QDateTime::currentDateTime();
        QString createTime = datetime.toString("yyyy-MM-dd hh:mm:ss");

        qDebug() << "logicPath =" << logicPath;
        qDebug() << "realPath  =" << realPath;
        qDebug() << "createTime=" << createTime;
        qDebug() << "timeout   =" << timeout;
        qDebug() << "link      =" << link;

        bool res = handleCreateFileLink(realPath, link, createTime, timeout);

        PDU *respdu = mkPDU(link.toLocal8Bit().size() + 1);
        respdu->usPDUType = ENUM_MSG_TYPE_SHARE_FILE_LINK_REPONSE;

        if (res)
        {
            strcpy(respdu->usData, "success");
            strcpy((char *)respdu->usMsg, link.toLocal8Bit().constData());
        }
        else
        {
            strcpy(respdu->usData, "faild");
        }

        this->write((char *)respdu, respdu->usPDULen);

        free(respdu);
        respdu = NULL;

        break;
    }
    case ENUM_MSG_TYPE_GET_FILE_FROM_LINK_REQUEST:
    {
        qDebug() << "ENUM_MSG_TYPE_GET_FILE_FROM_LINK_REQUEST";

        QString strName = QString::fromLocal8Bit(pdu->usData);
        QString link = QString::fromLocal8Bit((char *)pdu->usMsg);
        char filePath[1024] = {0};

        qDebug() << "request user =" << strName;
        qDebug() << "request link =" << link;

        PDU *respdu = mkPDU(0);
        respdu->usPDUType = ENUM_MSG_TYPE_GET_FILE_FROM_LINK_REPONSE;

        int res = handleGetFileFromLink(link, filePath);
        qDebug() << "handleGetFileFromLink res =" << res;
        qDebug() << "resolved filePath =" << filePath;

        if (res == 0)
        {
            QFileInfo fileInfo(QString::fromLocal8Bit(filePath));

            if (!fileInfo.exists())
            {
                strcpy(respdu->usData, GET_FILE_FROM_LINK_FILENOTEXSITED);
            }
            else
            {
                strcpy(respdu->usData, GET_FILE_FROM_LINK_OK);

                QString desName = displayFileNameForClient(fileInfo);
                QString desPath = "./" + strName + "/" + desName;

                qDebug() << "desPath =" << desPath;

                if (fileInfo.isDir())
                {
                    bool ret = copyDir(fileInfo.absoluteFilePath(), desPath);
                    qDebug() << "copyDir ret =" << ret;
                }
                else
                {
    #ifdef Q_OS_WIN
                    QString targetPath;
                    if (isShortcutFile(fileInfo)) {
                        targetPath = resolveWindowsShortcut(fileInfo.absoluteFilePath());
                    } else {
                        targetPath = fileInfo.absoluteFilePath();
                    }

                    qDebug() << "targetPath =" << targetPath;

                    if (!targetPath.isEmpty()) {
                        bool ret = createWindowsShortcut(QFileInfo(targetPath).absoluteFilePath(),
                                                         desPath + ".lnk");
                        qDebug() << "createWindowsShortcut ret =" << ret;
                    } else {
                        qDebug() << "targetPath is empty";
                        strcpy(respdu->usData, UNKNOW_ERROR);
                    }
    #else
                    bool ret = QFile::copy(fileInfo.absoluteFilePath(), desPath);
                    qDebug() << "QFile::copy ret =" << ret;
    #endif
                }
            }
        }
        else if (res == -1)
        {
            strcpy(respdu->usData, UNKNOW_ERROR);
        }
        else if (res == -2)
        {
            strcpy(respdu->usData, GET_FILE_FROM_LINK_NOTEXISTED);
        }
        else if (res == -3)
        {
            strcpy(respdu->usData, GET_FILE_FROM_LINK_TIMEOUT);
        }

        this->write((char *)respdu, respdu->usPDULen);

        free(respdu);
        respdu = NULL;

        break;
    }
    default:
        break;
    }

    // 此时usData已被正确写入，可正常打印
    //qDebug() << "pduLen =  " << pduLen << " usData:" << pdu->usData;

    free(pdu);
    pdu = NULL;
}

void MyTcpSocket::handleUserOffline()
{
    DBHelper * helper = DBHelper::getInstance();
    if(helper->createConnect())
    {
        QSqlQuery query;
        query.prepare("update tb_user set online=0 where name=:name");
        query.bindValue(":name",this->m_userName);
        query.exec();
    }


    helper->destoryConnect();

    emit offline(this);

}
