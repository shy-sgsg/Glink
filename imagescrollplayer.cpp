#include "imagescrollplayer.h"
#include <QPainter>
#include <QDebug>

ImageScrollPlayer::ImageScrollPlayer(QWidget *parent)
    : QWidget(parent),
    m_scrollSpeed(50),  // 默认速度50像素/秒
    m_scrollOffset(0),
    m_totalHeight(0),   // 新增：总高度
    m_targetWidth(0)    // 新增：目标宽度
{
    m_scrollTimer = new QTimer(this);
    connect(m_scrollTimer, &QTimer::timeout, this, &ImageScrollPlayer::updateScrollPosition);

    resize(1024, 768);
    setWindowTitle("图片上下滚动播放");
}

void ImageScrollPlayer::addNewImage(const QString &imagePath)
{
    QPixmap pixmap(imagePath);
    if (!pixmap.isNull()) {
        m_originalImages.append(pixmap); // 将原始图片存入新列表
        scaleImagesForDisplay();         // 调用新函数进行缩放和布局
        update();
    } else {
        qDebug() << "无法加载图片:" << imagePath;
    }
}

void ImageScrollPlayer::resizeEvent(QResizeEvent *event)
{
    scaleImagesForDisplay();
    QWidget::resizeEvent(event);
}

void ImageScrollPlayer::scaleImagesForDisplay()
{
    if (m_originalImages.isEmpty()) return;

    m_targetWidth = width() * 1;
    m_totalHeight = 0;
    m_imageHeights.clear();
    m_images.clear();

    for (int i = 0; i < m_originalImages.size(); ++i) {
        const QPixmap &originalPix = m_originalImages[i];

        QSize scaledSize = originalPix.size();
        scaledSize.scale(m_targetWidth, QWIDGETSIZE_MAX, Qt::KeepAspectRatio);

        m_images.append(originalPix.scaled(scaledSize, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        m_imageHeights.append(scaledSize.height());
        m_totalHeight += scaledSize.height();
    }

    adjustImagePositions();
    update();
}

void ImageScrollPlayer::setScrollSpeed(int speed)
{
    m_scrollSpeed = speed;
}

void ImageScrollPlayer::toggleScroll(bool start)
{
    if (start && !m_scrollTimer->isActive()) {
        m_scrollTimer->start(30);
    } else if (!start && m_scrollTimer->isActive()) {
        m_scrollTimer->stop();
    }
}

void ImageScrollPlayer::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);

    painter.fillRect(rect(), Qt::black);

    for (int i = 0; i < m_images.size(); ++i) {
        const QPixmap &pix = m_images[i];
        const QPoint &pos = m_imagePositions[i];

        // 只绘制在窗口可见区域内的图片
        if (pos.y() + pix.height() > 0 && pos.y() < height()) {
            painter.drawPixmap(pos, pix);
        }
    }
}

void ImageScrollPlayer::updateScrollPosition()
{
    if (m_images.isEmpty()) return;

    qreal distancePerFrame = (m_scrollSpeed / 1000.0) * 30;
    m_scrollOffset += distancePerFrame;

    // 当滚动超过总高度时，重置为0，实现循环
    // if (m_scrollOffset >= m_totalHeight) {
    //     m_scrollOffset = 0;
    // }

    adjustImagePositions();
    update();
}

void ImageScrollPlayer::adjustImagePositions()
{
    if (m_images.isEmpty()) return;

    m_imagePositions.clear();
    qreal currentY = -m_scrollOffset;

    // 依次排列图片，实现上下无缝拼接
    for (int i = 0; i < m_images.size(); ++i) {
        // 计算图片X坐标（水平居中）
        int xPos = (width() - m_images[i].width()) / 2;
        m_imagePositions.append(QPoint(xPos, currentY));
        currentY += m_imageHeights[i];
    }
}
