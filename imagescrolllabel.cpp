#include "imagescrolllabel.h"
#include <QPainter>
#include <QResizeEvent>

// 1. 构造函数（已正确添加类作用域，无需修改）
ImageScrollLabel::ImageScrollLabel(QWidget *parent)
    : QLabel(parent)
{
    setAlignment(Qt::AlignCenter);
}

// 2. setImage：添加 ImageScrollLabel:: 作用域
void ImageScrollLabel::setImage(const QPixmap &pixmap)
{
    m_originalPixmap = pixmap;  // 现在能正确访问私有成员 m_originalPixmap
    updateScaledImage();        // 调用私有辅助函数
    update();                   // 触发 paintEvent 重绘
}

// 3. resizeEvent：添加类作用域 + 保留 override（头文件已声明，cpp 中可省略但建议保持一致）
void ImageScrollLabel::resizeEvent(QResizeEvent *event)
{
    QLabel::resizeEvent(event);  // 调用父类的 resizeEvent
    updateScaledImage();         // 窗口缩放时重新计算图片尺寸
}

// 4. paintEvent：添加类作用域
void ImageScrollLabel::paintEvent(QPaintEvent *event)
{
    QLabel::paintEvent(event);  // 先执行父类的绘制逻辑
    if (m_scaledPixmap.isNull()) return;  // 无图片时跳过

    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);  // 平滑缩放，减少锯齿

    // 计算图片居中位置（窗口中心与图片中心对齐）
    int x = (width() - m_scaledPixmap.width()) / 2;
    int y = (height() - m_scaledPixmap.height()) / 2;

    painter.drawPixmap(x, y, m_scaledPixmap);  // 绘制缩放后的图片
}

// 5. updateScaledImage：添加类作用域（私有函数，仅类内部调用）
void ImageScrollLabel::updateScaledImage()
{
    if (m_originalPixmap.isNull()) {
        m_scaledPixmap = QPixmap();  // 无原始图片时，清空缩放图片
        return;
    }

    // 计算缩放比例：保持图片宽高比，确保图片完全显示在窗口内
    qreal scaleX = (qreal)width() / m_originalPixmap.width();   // 水平方向缩放比例
    qreal scaleY = (qreal)height() / m_originalPixmap.height(); // 垂直方向缩放比例
    qreal scale = qMin(scaleX, scaleY);  // 取较小比例，避免图片超出窗口

    // 高质量缩放：Qt::KeepAspectRatio 保持宽高比，Qt::SmoothTransformation 平滑缩放
    m_scaledPixmap = m_originalPixmap.scaled(
        m_originalPixmap.size() * scale,  // 缩放后的尺寸
        Qt::KeepAspectRatio,
        Qt::SmoothTransformation
    );
}
