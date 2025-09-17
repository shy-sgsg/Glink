#include "SarReceiver.h"
#include "package_sar_data.h"
#include <QDebug>
#include <QDir>
#include <QFileInfo>

SarReceiver::SarReceiver(const QString& savePath, QObject *parent)
    : QObject(parent),
    m_tcpServer(new QTcpServer(this)),
    m_savePath(savePath)
{
    connect(m_tcpServer, &QTcpServer::newConnection, this, &SarReceiver::onNewConnection);
//    checkAndCreateSaveDir();
}

// 启动服务器逻辑（不变，仅补充路径检查）
bool SarReceiver::startServer(quint16 port)
{
    if (m_tcpServer->isListening()) {
        emit messageReceived("服务器已在监听，无需重复启动。");
        return true;
    }

    // 启动前再次检查路径（防止路径被删除）
    if (!checkAndCreateSaveDir()) {
        emit messageReceived("服务器启动失败：保存路径无法创建或访问。");
        return false;
    }

    if (!m_tcpServer->listen(QHostAddress::Any, port)) {
        QString errMsg = QString("服务器无法启动! 错误: %1").arg(m_tcpServer->errorString());
        emit messageReceived(errMsg);
        qCritical() << errMsg;
        return false;
    } else {
        QString succMsg = QString("服务器已在端口 %1 上监听").arg(port);
        emit messageReceived(succMsg);
        qDebug() << succMsg;
        return true;
    }
}

bool SarReceiver::stopServer()
{
    if (m_tcpServer && m_tcpServer->isListening()) {
        m_tcpServer->close();
        emit messageReceived("服务器已停止监听。");
        qDebug() << "服务器已停止监听。";
        return true;
    }
    emit messageReceived("服务器未在运行，无需停止。");
    return false;
}

// 动态更新保存路径（UI 文本框变化时调用）
void SarReceiver::setSavePath(const QString& newSavePath)
{
    if (newSavePath == m_savePath) {
        return;  // 路径未变化，无需处理
    }

    // 检查新路径是否有效
    QDir newDir(newSavePath);
    if (!newDir.exists() && !newDir.mkpath(".")) {  // 不存在则尝试创建
        emit messageReceived(QString("路径更新失败：无法创建路径 %1").arg(newSavePath));
        return;
    }

    // 更新路径并通知
    m_savePath = newSavePath;
    emit messageReceived(QString("文件保存路径已更新为：%1").arg(m_savePath));
    qDebug() << "Save path updated to:" << m_savePath;
}

// 辅助函数：检查路径是否存在，不存在则创建
bool SarReceiver::checkAndCreateSaveDir()
{
    QDir saveDir(m_savePath);
    if (saveDir.exists()) {
        return true;  // 路径存在，直接返回
    }

    // 路径不存在，尝试创建（mkpath 支持创建多级目录）
    if (saveDir.mkpath(".")) {
        emit messageReceived(QString("保存路径不存在，已自动创建：%1").arg(m_savePath));
        return true;
    } else {
        emit messageReceived(QString("无法创建保存路径：%1").arg(m_savePath));
        return false;
    }
}

void SarReceiver::onNewConnection()
{
    QTcpSocket* clientSocket = m_tcpServer->nextPendingConnection();
    QString clientInfo = QString("%1:%2").arg(clientSocket->peerAddress().toString()).arg(clientSocket->peerPort());
    // emit messageReceived(QString("来自 %1 的新连接。").arg(clientInfo));

    connect(clientSocket, &QTcpSocket::readyRead, this, &SarReceiver::onReadyRead);
    connect(clientSocket, &QTcpSocket::disconnected, this, &SarReceiver::onSocketDisconnected);
//    connect(clientSocket, QOverload<QAbstractSocket::SocketError>::of(&QTcpSocket::errorOccurred),
//            this, &SarReceiver::onSocketError);

    // 关键修改：使用 m_savePath 拼接文件路径（不再硬编码路径）
    QFile* rawDataFile = new QFile(this);
    QString fileName = QString("%1/raw_data_%2.bin")
                       .arg(m_savePath)  // 动态使用当前保存路径
                       .arg(QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss.zzz"));
    rawDataFile->setFileName(fileName);

    if (!rawDataFile->open(QIODevice::WriteOnly)) {
        emit transferFailed(QString("无法创建原始数据文件：%1，错误：%2").arg(fileName).arg(rawDataFile->errorString()));
        delete rawDataFile;
        return;
    }

    m_clientFiles[clientSocket] = rawDataFile;
    // emit messageReceived(QString("已为新连接创建原始数据文件：%1").arg(fileName));
}

void SarReceiver::onReadyRead()
{
    QTcpSocket* socket = qobject_cast<QTcpSocket*>(sender());
    if (!socket) return;
    if (!m_clientFiles.contains(socket)) return;

    QFile* rawDataFile = m_clientFiles[socket];
    QByteArray data = socket->readAll();
    qint64 bytesWritten = rawDataFile->write(data);
    if (bytesWritten != data.size()) {
        emit messageReceived(QString("警告: 写入文件时发生错误，数据未完全写入。"));
    }

    // // ✅ 尝试发送 "OK" 确认消息
    // QByteArray ack = "OK";
    // qint64 bytesSent = socket->write(ack);
    // if (bytesSent > 0) {
    //     emit messageReceived(QString("已向客户端发送确认消息 'OK'。"));
    // } else {
    //     // 这行代码会执行，并打印错误，因为连接已经断开
    //     emit messageReceived(QString("尝试发送确认消息失败，套接字已断开。"));
    // }
}

void SarReceiver::onSocketDisconnected()
{
    QTcpSocket* socket = qobject_cast<QTcpSocket*>(sender());
    if (!socket) return;

    if (m_clientFiles.contains(socket)) {
        QFile* rawDataFile = m_clientFiles.take(socket);
        QString binFilePath = rawDataFile->fileName();
        rawDataFile->close();
        emit messageReceived(QString("接收到新文件"));

        delete rawDataFile; // 释放内存

        // --- 调用解包函数的核心逻辑 ---
        qDebug() << "Calling unpackage_sar_data for file:" << binFilePath;

        // 1. 生成输出文件名
        QFileInfo binFileInfo(binFilePath);
        QString outputFileName = binFileInfo.path() + QDir::separator() + binFileInfo.baseName().replace("raw_data", "unpacked_image") + ".jpg";

        // 2. 调用解包函数
        if (unpackage_sar_data(binFilePath, outputFileName)) {
            // emit messageReceived(QString("文件已成功解包，图像保存为：%1").arg(outputFileName));
        } else {
            emit messageReceived(QString("文件解包失败：%1").arg(binFilePath));
        }
    }
    socket->deleteLater();
}

void SarReceiver::onSocketError(QAbstractSocket::SocketError socketError)
{
    QTcpSocket* socket = qobject_cast<QTcpSocket*>(sender());
    if (!socket) return;

    if (socketError != QAbstractSocket::RemoteHostClosedError) {
        emit transferFailed(QString("套接字错误：%1").arg(socket->errorString()));
    } else {
        // 忽略这个特定的错误，因为它是正常的传输结束信号
        // emit messageReceived("远程主机已关闭连接，这是正常的传输结束。");
    }
}
