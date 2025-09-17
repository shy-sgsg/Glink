#ifndef IMAGESCROLLPLAYER_H
#define IMAGESCROLLPLAYER_H

#include <QWidget>
#include <QTimer>
#include <QPixmap>
#include <QVector>
#include <QPoint>

class ImageScrollPlayer : public QWidget
{
    Q_OBJECT
public:
    explicit ImageScrollPlayer(QWidget *parent = nullptr);

    // 添加新图片到滚动序列
    void addNewImage(const QString &imagePath);
    // 设置滚动速度(像素/秒)
    void setScrollSpeed(int speed);
    // 开始/暂停滚动
    void toggleScroll(bool start);
    void setImage(const QPixmap &pixmap);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void updateScrollPosition();

private:
    QTimer *m_scrollTimer;
    int m_scrollSpeed;      // 滚动速度，单位：像素/秒
    qreal m_scrollOffset;   // 滚动偏移量

    QVector<QPixmap> m_originalImages;
    QVector<QPixmap> m_images;
    QVector<int> m_imageHeights;    // 存储每张图片的缩放后高度
    QVector<QPoint> m_imagePositions; // 存储每张图片的位置

    int m_totalHeight; // 所有图片总高度
    int m_targetWidth; // 目标宽度

private:
    void adjustImagePositions();
    void scaleImagesForDisplay(); // 新增一个处理图片缩放的私有函数
};

#endif // IMAGESCROLLPLAYER_H
