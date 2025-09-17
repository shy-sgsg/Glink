#ifndef SARRECEIVER_H
#define SARRECEIVER_H

#include <QObject>
#include <QTcpSocket>
#include <QFile>
#include <QDateTime>
#include <QTcpServer>
#include <QMap>
#include <QString>

class SarReceiver : public QObject
{
    Q_OBJECT

public:
    explicit SarReceiver(const QString& savePath, QObject *parent = nullptr);  // 构造函数不再传 port，不执行 listen
    bool startServer(quint16 port);  // 新增：单独的启动函数
    bool stopServer();
    void setSavePath(const QString& newSavePath);
signals:
    // 传输完成时发送，传递保存的文件路径
    void transferFinished(const QString& outputPath);
    // 传输失败时发送
    void transferFailed(const QString& errorMessage);
    // 用于日志消息
    void messageReceived(const QString& message);

private slots:
    void onNewConnection();
    void onReadyRead();
    void onSocketDisconnected();
    void onSocketError(QAbstractSocket::SocketError socketError);

private:
    QTcpServer* m_tcpServer;
    QMap<QTcpSocket*, QFile*> m_clientFiles; // 管理每个客户端的原始数据文件
    QString m_savePath;

    // 辅助函数：检查保存路径是否存在，不存在则创建
    bool checkAndCreateSaveDir();
};

#endif // SARRECEIVER_H
