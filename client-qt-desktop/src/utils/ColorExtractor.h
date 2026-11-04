#pragma once

#include <QPixmap>
#include <QImage>
#include <QColor>
#include <QMap>
#include <algorithm>

/**
 * @brief 封面主色提取工具 — 消除 ImmersivePlayer/FullScreenLyric 重复代码
 *
 * 从专辑封面图像中统计主导颜色，用于动态背景渐变。
 * 将 16x16 缩略图中的像素量化后取出现次数最多的颜色。
 */
class ColorExtractor
{
public:
    /// 从 QPixmap 提取主色，默认深紫色兜底
    static QColor extract(const QPixmap& px)
    {
        if (px.isNull()) return QColor(42, 32, 64);

        QImage img = px.scaled(16, 16, Qt::KeepAspectRatio, Qt::SmoothTransformation).toImage();
        QMap<QRgb, int> hist;
        for (int y = 0; y < img.height(); ++y) {
            for (int x = 0; x < img.width(); ++x) {
                QRgb rgb = img.pixel(x, y);
                int r = ((qRed(rgb)   + 24) / 48) * 48;
                int g = ((qGreen(rgb) + 24) / 48) * 48;
                int b = ((qBlue(rgb)  + 24) / 48) * 48;
                QRgb q = qRgb((std::min)(r, 240), (std::min)(g, 240), (std::min)(b, 240));
                hist[q]++;
            }
        }

        QRgb dominant = qRgb(42, 32, 64);
        int maxCount = 0;
        for (auto it = hist.begin(); it != hist.end(); ++it) {
            if (it.value() > maxCount) {
                maxCount = it.value();
                dominant = it.key();
            }
        }
        return QColor(dominant);
    }

    /// 根据主色生成径向渐变背景样式表
    static QString gradientStyle(const QColor& dominant)
    {
        int r = (std::max)(10, dominant.red()   - 30);
        int g = (std::max)(0,  dominant.green() - 20);
        int b = (std::max)(5,  dominant.blue()  - 15);
        QColor dark(r, g, b);

        return QString(
            "background: qradialgradient(cx:0.35 cy:0.3 radius:0.7,"
            " fx:0.3 fy:0.25,"
            " stop:0 %1, stop:0.6 %2, stop:1 %3);"
        ).arg(dominant.name()).arg(dark.name()).arg(dark.darker(120).name());
    }
};
