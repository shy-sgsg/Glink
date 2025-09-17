#ifndef RAWDATARECEIVER_H
#define RAWDATARECEIVER_H

#include <QObject>
#include <QTcpSocket>
#include <QFile>
#include <QDateTime> // 用于生成文件名

class RawDataReceiver : public QObject
{
    Q_OBJECT

public:
    explicit RawDataReceiver(QTcpSocket* socket, const QString& saveDir, QObject *parent = nullptr);
    ~RawDataReceiver(); // 新增析构函数来关闭文件

signals:
    void fileReceived(const QString& filePath);
    void messageReceived(const QString& message);
    void finished();

private slots:
    void onReadyRead();
    void onSocketDisconnected();
    void onSocketError(QAbstractSocket::SocketError socketError);

private:
    QTcpSocket* m_socket;
    QFile m_file; // 直接使用 QFiless 作为成员变量
};

#endif // RAWDATARECEIVER_H
