#ifndef FILERECEIVER_H
#define FILERECEIVER_H

#include <QObject>
#include <QTcpSocket>
#include <QByteArray>
#include <QVector>
#include <QMap>
#include <QFile>

// 请确保已包含以下两个头文件
#include "package_sar_data.h"
#include "image_utils.h"

class FileReceiver : public QObject
{
    Q_OBJECT

public:
    explicit FileReceiver(QTcpSocket* socket, const QString& saveDir, QObject *parent = nullptr);

signals:
    void fileReceived(const QString& filePath);
    void messageReceived(const QString& message);
    void finished();

private slots:
    void onReadyRead();
    void onSocketDisconnected();
    void onSocketError(QAbstractSocket::SocketError socketError);

private:
    void processReceivedData();
    bool tryParseFrame();
    bool saveImage(const std::vector<uint8_t>& imageData, const SAR_DataInfo& dataInfo);
    void cleanup();

    QTcpSocket* m_socket;
    QString m_saveDir;
    QByteArray m_buffer;
    std::vector<uint8_t> m_fullMessage;
    uint16_t m_totalPackets = 0;
    uint32_t m_imageSize = 0;
    uint16_t m_imageNumber = 0;
};

#endif // FILERECEIVER_H
