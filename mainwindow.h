#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QListWidget>
#include <QLabel>
#include <QPushButton>
#include <QFileSystemWatcher>
#include <QSplitter>
#include <QTcpServer>
#include <QCheckBox>
#include <QLineEdit>
#include <QPushButton>
#include <QHostAddress>
#include "imagescrollplayer.h"
#include "SarReceiver.h"

// 前向声明 UI 类
namespace Ui {
class MainWindow;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

public slots:
    void onFileReceived(const QString& filePath);

private slots:
    void openReceiveDirectory(); // 打开接收文件目录的槽函数
    void openSelectedImage();    // 打开选中图片进行预览的槽函数
    void refreshFileList();      // 刷新文件列表
    void previewImage(QListWidgetItem* item); // 新增槽函数，用于在点击文件列表时预览图片
    void handleDirectoryChanged(const QString& path);
    void handleReceivePathChanged(const QString& path);
    void onFileListDoubleClicked(QListWidgetItem* item);
    void onBrowseReceiveButtonClicked();
    void onMessageReceived(const QString& message);
    void on_toggleServerButton_clicked();
    void onOpenScrollPlayerClicked();
    void onScrollWindowClosed();

protected:
   void mousePressEvent(QMouseEvent *event) override;
   void mouseMoveEvent(QMouseEvent *event) override;
   void wheelEvent(QWheelEvent *event) override;

private:
   void updateImagePreview(); // 用于更新图片显示

private:
    Ui::MainWindow *ui;

    QString m_receiveDir;
    QFileSystemWatcher* m_watcher;
    QPixmap m_originalPixmap; // 原始图片
    QPixmap m_scaledPixmap;   // 缩放后的图片
    qreal m_scaleFactor;      // 缩放比例
    QPoint m_lastMousePos;    // 上次鼠标位置，用于拖动
    QPoint m_imageOffset;     // 图片偏移量，用于拖动
    SarReceiver* m_sarReceiver;
    ImageScrollPlayer *m_imageScrollPlayer; // 新增滚动播放器
    bool m_isServerRunning;
};

#endif // MAINWINDOW_H
