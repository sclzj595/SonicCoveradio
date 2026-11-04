#pragma once

#include <QSlider>
#include <QMouseEvent>

/**
 * @brief 进度条组件（SonicCoveradio 公共组件）
 *
 * 职责：
 *  - 统一播放进度条样式（品牌渐变 sub-page）
 *  - 暴露 fraction 接口（0.0~1.0），屏蔽 QSlider 的 0~N 整数细节
 *
 * 用法：
 *  auto* bar = new SCProgressBar(parent);
 *  bar->setFraction(0.35);            // 设置到 35%
 *  connect(bar, &SCProgressBar::seekRequested, this, [](double f){ ... });
 */
class SCProgressBar : public QSlider
{
    Q_OBJECT
public:
    explicit SCProgressBar(QWidget* parent = nullptr)
        : QSlider(Qt::Horizontal, parent)
    {
        setObjectName("scProgressBar");
        setRange(0, 1000);   // 内部分辨率 1000，足够平滑
        setFixedHeight(6);
        setPageStep(100);
        // 拖动释放后发射跳转请求
        connect(this, &QSlider::sliderReleased, this, [this]() {
            emit seekRequested(fraction());
        });
    }

    /// 设置进度比例（0.0~1.0）
    void setFraction(double f)
    {
        if (f < 0) f = 0;
        if (f > 1) f = 1;
        setValue(int(f * 1000));
    }

    /// 获取当前进度比例
    double fraction() const { return value() / 1000.0; }

protected:
    void mousePressEvent(QMouseEvent* e) override
    {
        // 点击即跳转（QSlider 默认是跳半页）
        if (e->button() == Qt::LeftButton) {
            double f = double(e->position().x()) / width();
            setFraction(f);
            emit seekRequested(f);
        }
        QSlider::mousePressEvent(e);
    }

signals:
    /// 用户拖动或点击触发的跳转请求
    void seekRequested(double fraction);
};
