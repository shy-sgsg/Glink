#include "mainwindow.h"
#include "imagepreviewlabel.h"
#include "fullscreenimagepreview.h"
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QWidget>
#include <QDir>
#include <QMessageBox>
#include <QDesktopServices>
#include <QUrl>
#include <QDebug>
#include <QPixmap>
#include <QScrollBar>
#include <QApplication>
#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QLabel>
#include <QFileDialog>
#include "ui_mainwindow.h"
#include <QTcpServer>
#include "SarReceiver.h"
#include <QLineEdit>
#include <QLabel>

QString mainFolderPath = "E:/AIR/小长ISAR/实时数据回传/receive";
QString ipAddress = "0.0.0.0";
quint16 port = 65432;

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_scaleFactor(1.0)
    , m_imageOffset(0, 0)
    , m_watcher(new QFileSystemWatcher(this))
    , m_imageScrollPlayer(nullptr)
    , m_sarReceiver(nullptr)
    , m_isServerRunning(false)
{
    ui->setupUi(this); // ✅ 设置界面

    setWindowTitle("文件接收服务器");
    setMinimumSize(800, 600);
    ui->serverAddressLineEdit->setPlaceholderText("请输入要监听的 IP 地址");
    ui->serverPortLineEdit->setPlaceholderText("请输入要监听的端口号");
    ui->receivePathLineEdit->setPlaceholderText("请输入接收文件保存的路径");

    // 设置默认保存路径（同步到 UI 和 m_receiveDir）
    m_receiveDir = mainFolderPath;
    ui->receivePathLineEdit->setText(m_receiveDir);
    ui->serverAddressLineEdit->setText(ipAddress);
    ui->serverPortLineEdit->setText(QString::number(port));

    m_sarReceiver = new SarReceiver(m_receiveDir, this);

    connect(m_sarReceiver, &SarReceiver::messageReceived, this, &MainWindow::onMessageReceived);
    connect(m_sarReceiver, &SarReceiver::transferFinished, this, &MainWindow::onFileReceived);

   connect(ui->fileListWidget, &QListWidget::itemDoubleClicked, this, &MainWindow::onFileListDoubleClicked);
   connect(ui->fileListWidget, &QListWidget::itemClicked, this, &MainWindow::previewImage);
    connect(ui->browseReceiveButton, &QPushButton::clicked, this, &MainWindow::onBrowseReceiveButtonClicked);
    connect(ui->receivePathLineEdit, &QLineEdit::textChanged, this, &MainWindow::handleReceivePathChanged);
   connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, &MainWindow::handleDirectoryChanged);

    // 核心同步信号：UI 路径文本框变化 → 调用 SarReceiver::setSavePath 更新路径
    connect(ui->receivePathLineEdit, &QLineEdit::textChanged,
            this, [this](const QString& newPath) {
                if (m_sarReceiver) {
                    m_sarReceiver->setSavePath(newPath);  // 同步更新 SarReceiver 路径
                }
                m_receiveDir = newPath;  // 同步更新 MainWindow 的 m_receiveDir
                // 同步更新文件监控路径（如果需要）
                m_watcher->removePaths(m_watcher->directories());
                if (!newPath.isEmpty()) {
                    m_watcher->addPath(newPath);
                }
            });

    m_watcher->addPath(m_receiveDir);
    setMouseTracking(true);
    refreshFileList();

   connect(ui->openScrollWindow, &QPushButton::clicked, this, &MainWindow::onOpenScrollPlayerClicked);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::on_toggleServerButton_clicked()
{
    if (!m_isServerRunning) {
        // Server is currently stopped, so start it
        QString ipAddress = ui->serverAddressLineEdit->text();
        quint16 port = ui->serverPortLineEdit->text().toUShort();

        if (ipAddress.isEmpty() || port == 0) {
            QMessageBox::warning(this, "警告", "IP地址或端口号无效，请检查输入！");
            return;
        }

        ui->toggleServerButton->setEnabled(false); // Disable button during startup
        if (m_sarReceiver->startServer(port)) {
            m_isServerRunning = true;
            ui->toggleServerButton->setText("停止服务器");
            ui->serverAddressLineEdit->setReadOnly(true);
            ui->serverPortLineEdit->setReadOnly(true);
            ui->toggleServerButton->setEnabled(true);
            // onMessageReceived(tr("服务器已启动并正在监听。"));
        } else {
            ui->toggleServerButton->setEnabled(true);
            // onMessageReceived(tr("服务器启动失败。"));
        }
    } else {
        // Server is currently running, so stop it
        m_sarReceiver->stopServer(); // Call the stop function
        m_isServerRunning = false;
        ui->toggleServerButton->setText("启动服务器");
        ui->serverAddressLineEdit->setReadOnly(false);
        ui->serverPortLineEdit->setReadOnly(false);
        // onMessageReceived(tr("服务器已停止。"));
    }
}

void MainWindow::onOpenScrollPlayerClicked()
{
   if (!m_imageScrollPlayer) {
       m_imageScrollPlayer = new ImageScrollPlayer;

       // 关键修改：设置窗口关闭时自动销毁
       m_imageScrollPlayer->setAttribute(Qt::WA_DeleteOnClose);

       // 加载已有的图片
       QDir dir(m_receiveDir);
       QStringList filters;
       filters << "*.jpg" << "*.png" << "*.bmp" << "*.tif";
       // 按照时间降序排序（最新接收的排在最后面）
       QFileInfoList fileList = dir.entryInfoList(filters, QDir::Files | QDir::NoDotAndDotDot, QDir::Time | QDir::Reversed);

       // 按时间顺序添加（最新的在最后）
       for (const QFileInfo& fileInfo : fileList) {
           m_imageScrollPlayer->addNewImage(fileInfo.filePath());
       }

       m_imageScrollPlayer->setScrollSpeed(30); // 设置滚动速度
       m_imageScrollPlayer->toggleScroll(true); // 开始滚动

       // 关键修改：连接窗口关闭信号到自定义槽函数
       connect(m_imageScrollPlayer, &QWidget::destroyed, this, &MainWindow::onScrollWindowClosed);

       m_imageScrollPlayer->show();
   } else {
       m_imageScrollPlayer->raise();
       m_imageScrollPlayer->activateWindow();
   }
}

void MainWindow::onScrollWindowClosed()
{
   // 窗口关闭后重置指针
   m_imageScrollPlayer = nullptr;
}

void MainWindow::onMessageReceived(const QString& message)
{
    if (ui->messageLogTextEdit) {
        ui->messageLogTextEdit->append(
            QString("[%1] %2").arg(QDateTime::currentDateTime().toString("hh:mm:ss")).arg(message)
            );
        // 自动滚动到底部
        QScrollBar* sb = ui->messageLogTextEdit->verticalScrollBar();
        sb->setValue(sb->maximum());
    }
}

void MainWindow::handleReceivePathChanged(const QString& newPath)
{
    m_receiveDir = newPath;
    // 移除旧路径的监控，添加新路径
    m_watcher->removePaths(m_watcher->directories());
    m_watcher->addPath(m_receiveDir);
//    refreshFileList();
}

void MainWindow::openReceiveDirectory()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_receiveDir));
}

void MainWindow::handleDirectoryChanged(const QString& path)
{
   Q_UNUSED(path);
   qDebug() << "接收目录发生变化，正在刷新列表...";
   refreshFileList();
}

void MainWindow::onFileListDoubleClicked(QListWidgetItem* item) {
   if (!item) {
       return;
   }

   QString filePath = QDir(m_receiveDir).filePath(item->text());

   QPixmap pixmap(filePath);
   if (pixmap.isNull()) {
       QMessageBox::warning(this, "错误", "无法加载图片文件或文件不是图片格式。");
       return;
   }

   // 创建并显示全屏预览窗口
   FullscreenImagePreview* preview = new FullscreenImagePreview(this);
   preview->setPixmap(pixmap);
   preview->setAttribute(Qt::WA_DeleteOnClose); // ✅ 窗口关闭时自动删除对象
   preview->show();
}

void MainWindow::onBrowseReceiveButtonClicked()
{
    QString selectedDir = QFileDialog::getExistingDirectory(this, "选择文件保存目录", ui->receivePathLineEdit->text());
    if (!selectedDir.isEmpty()) {
        ui->receivePathLineEdit->setText(selectedDir);
    }
}

void MainWindow::previewImage(QListWidgetItem* item)
{
   if (!item) {
       return;
   }

   QString filePath = QDir(m_receiveDir).filePath(item->text());

   QPixmap pixmap;
   pixmap.load(filePath);
   if (pixmap.isNull()) {
       QMessageBox::warning(this, "错误", "无法加载图片文件或文件不是图片格式。");
       ui->imagePreviewLabel->clear();
       return;
   }

   ui->imagePreviewLabel->setOriginalPixmap(pixmap);
}

void MainWindow::openSelectedImage()
{
   // 这个槽函数现在可以被移除了，或者保持原样。我们已经有了 previewImage。
   // 为了保持和之前代码的兼容性，您可以将它重定向到 previewImage。
   // previewImage(m_fileListWidget->currentItem());
}

void MainWindow::refreshFileList()
{
    ui->fileListWidget->clear();
    ui->imagePreviewLabel->clear();
    ui->imagePreviewLabel->setText("图片预览");
    m_originalPixmap = QPixmap();
    m_scaledPixmap = QPixmap();

    QDir dir(m_receiveDir);
    if (!dir.exists()) {
        QMessageBox::warning(this, "错误", "接收目录不存在，请检查路径。");
        return;
    }

    QStringList filters;
    filters << "*.jpg" << "*.png" << "*.bmp" << "*.tif";
    QFileInfoList fileList = dir.entryInfoList(filters, QDir::Files | QDir::NoDotAndDotDot, QDir::Time | QDir::Reversed);

    for (const QFileInfo& fileInfo : fileList) {
        ui->fileListWidget->addItem(fileInfo.fileName());
    }
}

void MainWindow::onFileReceived(const QString& filePath)
{
    qDebug() << "文件已接收：" << filePath << "，正在刷新列表。";

    // 消息日志显示文件接收信息
    onMessageReceived(QString("已成功接收文件：%1").arg(QFileInfo(filePath).fileName()));

    refreshFileList();

    // 如果滚动播放器已打开，添加新图片
    if (m_imageScrollPlayer) {
        m_imageScrollPlayer->addNewImage(filePath);
    }
}

void MainWindow::updateImagePreview()
{
   if (m_originalPixmap.isNull()) {
       return;
   }

   // 根据缩放比例缩放图片
   m_scaledPixmap = m_originalPixmap.scaled(m_originalPixmap.size() * m_scaleFactor, Qt::KeepAspectRatio, Qt::SmoothTransformation);

   // 创建一个空白图片作为画布
   QPixmap canvas(ui->imagePreviewLabel->size());
   canvas.fill(Qt::white); // 或其他背景色

   QPainter painter(&canvas);
   // 绘制缩放后的图片，并应用偏移量
   painter.drawPixmap(m_imageOffset.x(), m_imageOffset.y(), m_scaledPixmap);
   ui->imagePreviewLabel->setPixmap(canvas);
}

void MainWindow::mousePressEvent(QMouseEvent *event)
{
   // 检查鼠标是否在 m_imagePreviewLabel 的几何区域内
   if (ui->imagePreviewLabel->geometry().contains(event->pos())) {
       if (event->button() == Qt::LeftButton) {
           // 将鼠标位置转换为 m_imagePreviewLabel 的局部坐标
           m_lastMousePos = event->pos() - ui->imagePreviewLabel->pos();
       }
   }
}

void MainWindow::mouseMoveEvent(QMouseEvent *event)
{
   // 只有当鼠标左键按下且鼠标在预览区域内时才处理
   if (event->buttons() & Qt::LeftButton && ui->imagePreviewLabel->geometry().contains(event->pos())) {
       QPoint delta = event->pos() - (m_lastMousePos + ui->imagePreviewLabel->pos());
       m_imageOffset += delta;
       m_lastMousePos = event->pos() - ui->imagePreviewLabel->pos();
       updateImagePreview();
   }
}

void MainWindow::wheelEvent(QWheelEvent *event)
{
   // 检查鼠标滚轮事件是否发生在 m_imagePreviewLabel 的几何区域内
   if (ui->imagePreviewLabel->geometry().contains(event->position().toPoint())) {
       if (event->buttons() & Qt::LeftButton && !m_scaledPixmap.isNull()) {
           int delta = event->angleDelta().y();
           if (delta > 0) {
               m_scaleFactor *= 1.1; // 放大
           } else {
               m_scaleFactor /= 1.1; // 缩小
           }

           // 限制缩放比例在合理范围内
           if (m_scaleFactor < 0.1) {
               m_scaleFactor = 0.1;
           }
           if (m_scaleFactor > 10.0) {
               m_scaleFactor = 10.0;
           }

           updateImagePreview();
       }
   }
}
