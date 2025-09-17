#include "RawDataReceiver.h"
#include <QDebug>
#include <QDir>
#include <QFileInfo>

RawDataReceiver::RawDataReceiver(QTcpSocket* socket, const QString& saveDir, QObject *parent)
    : QObject(parent)
    , m_socket(socket)
{
    if (m_socket) {
        // 在构造函数中立即打开文件
        QDir dir(saveDir);
        if (!dir.exists()) {
            dir.mkpath(".");
        }

        QString fileName = QString("raw_data_%1.bin").arg(QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss"));
        QString filePath = dir.filePath(fileName);

        m_file.setFileName(filePath);
        if (!m_file.open(QIODevice::WriteOnly)) {
            emit messageReceived(QString("无法创建文件并保存数据：%1").arg(filePath));
        } else {
            emit messageReceived(QString("已创建文件 %1，开始接收数据并写入...").arg(filePath));
        }

        connect(m_socket, &QTcpSocket::readyRead, this, &RawDataReceiver::onReadyRead);
        connect(m_socket, &QTcpSocket::disconnected, this, &RawDataReceiver::onSocketDisconnected);
//        connect(m_socket, QOverload<QAbstractSocket::SocketError>::of(&QTcpSocket::errorOccurred), this, &RawDataReceiver::onSocketError);
    }
}

RawDataReceiver::~RawDataReceiver()
{
    // 确保析构时文件已关闭
    if (m_file.isOpen()) {
        m_file.close();
    }
}

void RawDataReceiver::onReadyRead()
{
    // 关键修改：直接将接收到的数据写入文件，而不是存入内存缓冲区
    if (m_file.isOpen()) {
        QByteArray data = m_socket->readAll();
        qint64 bytesWritten = m_file.write(data);
        if (bytesWritten != data.size()) {
            emit messageReceived("警告：写入文件时发生错误，数据未完全写入。");
        }
    }
}

void RawDataReceiver::onSocketDisconnected()
{
    if (m_file.isOpen()) {
        m_file.close();
        emit messageReceived(QString("客户端已断开连接，数据已保存到文件：%1").arg(m_file.fileName()));
        emit fileReceived(m_file.fileName());
    } else {
        emit messageReceived("客户端已断开连接。");
    }
    // 触发 MainWindow 中的 deleteLater
    emit finished();
}

void RawDataReceiver::onSocketError(QAbstractSocket::SocketError socketError)
{
    Q_UNUSED(socketError);
    if (m_file.isOpen()) {
        m_file.close();
    }
    emit messageReceived(QString("套接字错误：%1").arg(m_socket->errorString()));
    // 触发 MainWindow 中的 deleteLater
    emit finished();
}
