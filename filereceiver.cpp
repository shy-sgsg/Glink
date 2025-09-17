#include "filereceiver.h"
#include <QDebug>
#include <QDataStream>
#include <QDir>
#include <QFileInfo>

FileReceiver::FileReceiver(QTcpSocket* socket, const QString& saveDir, QObject *parent)
    : QObject(parent)
    , m_socket(socket)
    , m_saveDir(saveDir)
{
    if (m_socket) {
        connect(m_socket, &QTcpSocket::readyRead, this, &FileReceiver::onReadyRead);
        connect(m_socket, &QTcpSocket::disconnected, this, &FileReceiver::onSocketDisconnected);
//        connect(m_socket, QOverload<QAbstractSocket::SocketError>::of(&QTcpSocket::errorOccurred), this, &FileReceiver::onSocketError);
    }
}

void FileReceiver::onReadyRead()
{
    // 将新数据追加到缓冲区
    m_buffer.append(m_socket->readAll());

    // 持续处理缓冲区中的数据，直到无法解析出完整的帧
    while (m_buffer.size() >= 22) { // 最小帧头大小
        if (!tryParseFrame()) {
            break;
        }
    }
}

void FileReceiver::onSocketDisconnected()
{
    emit messageReceived("客户端已断开连接。");
    // 在这里 emit finished 信号，触发 MainWindow 中的 deleteLater
    emit finished();
}

void FileReceiver::onSocketError(QAbstractSocket::SocketError socketError)
{
    Q_UNUSED(socketError);
    emit messageReceived(QString("套接字错误：%1").arg(m_socket->errorString()));
    // 在这里 emit finished 信号，触发 MainWindow 中的 deleteLater
    emit finished();
}

bool FileReceiver::tryParseFrame()
{
    const size_t SAR_FRAME_HEADER_SIZE = 22;

    if (m_buffer.size() < SAR_FRAME_HEADER_SIZE) {
        return false;
    }

    // 核心修改：使用 QByteArray::constData() 和 memcpy 来读取数据，而不是 QDataStream
    const char* dataPtr = m_buffer.constData();

    uint16_t fixed_value;
    memcpy(&fixed_value, dataPtr, sizeof(uint16_t));

    if (fixed_value != 0x90E9) {
        // 帧头错误，丢弃数据
        emit messageReceived("接收到无效帧头，丢弃数据。");
        m_buffer.clear();
        return false;
    }

    // 读取其他帧头信息
    uint16_t image_number_in_frame;
    uint32_t current_image_size;
    uint16_t current_packet;
    uint16_t current_total_packets;
    uint16_t data_length;
    uint8_t checksum;

    // 使用 memcpy 从缓冲区读取，注意字节序
    memcpy(&image_number_in_frame, dataPtr + 8, sizeof(uint16_t));
    memcpy(&current_image_size, dataPtr + 10, sizeof(uint32_t));
    memcpy(&current_packet, dataPtr + 14, sizeof(uint16_t));
    memcpy(&current_total_packets, dataPtr + 16, sizeof(uint16_t));
    memcpy(&data_length, dataPtr + 18, sizeof(uint16_t));
    memcpy(&checksum, dataPtr + 20, sizeof(uint8_t));

    if (m_buffer.size() < SAR_FRAME_HEADER_SIZE + data_length + 1) {
        // 数据不足以解析完整数据包
        return false;
    }

    QByteArray payload = m_buffer.mid(SAR_FRAME_HEADER_SIZE, data_length);

    // 计算校验和
    uint8_t calculated_checksum = 0;
    for (char byte : payload) {
        calculated_checksum += static_cast<uint8_t>(byte);
    }

    // 验证校验和
    if (calculated_checksum != checksum) {
        emit messageReceived(QString("数据包 %1 校验和不匹配，丢弃数据。").arg(current_packet));
        m_buffer.clear();
        return false;
    }

    // 移除已处理的数据包
    m_buffer.remove(0, SAR_FRAME_HEADER_SIZE + data_length + 1);

    // 首次接收时，记录图像总信息
    if (m_totalPackets == 0) {
        m_totalPackets = current_total_packets;
        m_imageSize = current_image_size;
        m_imageNumber = image_number_in_frame;
        m_fullMessage.clear();
        m_fullMessage.reserve(m_imageSize + sizeof(SAR_DataInfo));
    }

    // 将数据信息部分追加到完整消息中
    m_fullMessage.insert(m_fullMessage.end(), payload.begin(), payload.end());

    emit messageReceived(QString("成功接收数据包 %1/%2").arg(current_packet).arg(m_totalPackets));

    // 检查是否所有包都已收到
    if (m_fullMessage.size() >= (m_imageSize + sizeof(SAR_DataInfo))) {
        emit messageReceived(QString("已接收完整的图像 %1，共 %2 个包。").arg(m_imageNumber).arg(m_totalPackets));

        // 验证完整消息的 SAR_DataInfo 内部校验和
        size_t data_info_fixed_size = 170;
        uint8_t internal_checksum_protocol_pos = m_fullMessage[data_info_fixed_size - 1];
        uint8_t internal_checksum = 0;

        for (size_t i = 0; i < data_info_fixed_size - 1; ++i) {
            internal_checksum += m_fullMessage[i];
        }

        if (internal_checksum != internal_checksum_protocol_pos) {
            emit messageReceived("SAR_DataInfo 内部校验和不匹配！");
        } else {
            // 解析 SAR_DataInfo 和图像数据
            SAR_DataInfo data_info;
            memcpy(&data_info, m_fullMessage.data(), data_info_fixed_size);
            std::vector<uint8_t> imageData(m_fullMessage.begin() + data_info_fixed_size, m_fullMessage.end());

            if (saveImage(imageData, data_info)) {
                emit fileReceived(QString("%1/%2.jpg").arg(m_saveDir).arg(data_info.message_count));
            } else {
                emit messageReceived("保存图像失败。");
            }
        }

        // 清理状态以准备接收下一张图像
        m_fullMessage.clear();
        m_totalPackets = 0;
        m_imageSize = 0;
        m_imageNumber = 0;
    }
    return true;
}

bool FileReceiver::saveImage(const std::vector<uint8_t>& imageData, const SAR_DataInfo& dataInfo)
{
    QDir dir(m_saveDir);
    if (!dir.exists()) {
        dir.mkpath(".");
    }

    QString filePath = QString("%1/%2.jpg").arg(m_saveDir).arg(dataInfo.message_count);
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        emit messageReceived(QString("无法打开文件进行保存：%1").arg(filePath));
        return false;
    }

    qint64 bytesWritten = file.write(reinterpret_cast<const char*>(imageData.data()), imageData.size());
    if (bytesWritten != static_cast<qint64>(imageData.size())) {
        emit messageReceived("写入文件失败。");
        return false;
    }

    file.close();
    return true;
}

void FileReceiver::cleanup()
{
    if (m_socket) {
        m_socket->disconnect();
        m_socket->deleteLater();
    }
}
