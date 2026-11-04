#pragma once

#include <QWidget>
#include <QPushButton>
#include <QHBoxLayout>
#include <QStyle>

/**
 * @brief 播放控制按钮组（SonicCoveradio 公共组件）
 *
 * 职责：
 *  - 统一封装 5 个控制按钮：上一首 / 播放 / 下一首 / 模式 / 歌词
 *  - 仅 UI，不持有播放器；通过信号通知外部
 *  - 播放按钮通过 setPlaying(bool) 切换图标
 *  - 模式按钮通过 setMode(int) 切换图标 + active 属性
 *
 * 用法：
 *  auto* ctrl = new SCPlayerControls(parent);
 *  connect(ctrl, &SCPlayerControls::playClicked, this, [](){ ... });
 *  ctrl->setPlaying(true);
 */
class SCPlayerControls : public QWidget
{
    Q_OBJECT
public:
    explicit SCPlayerControls(QWidget* parent = nullptr)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_StyledBackground, true);
        auto* lay = new QHBoxLayout(this);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setSpacing(12);

        m_prev = new QPushButton(QString::fromUtf8("⏮"));
        m_prev->setObjectName("ctrlBtn");
        m_prev->setFixedSize(36, 36);
        m_prev->setCursor(Qt::PointingHandCursor);
        connect(m_prev, &QPushButton::clicked, this, [this]() { emit prevClicked(); });
        lay->addWidget(m_prev);

        m_play = new QPushButton(QString::fromUtf8("▶"));
        m_play->setObjectName("playBtn");
        m_play->setFixedSize(48, 48);
        m_play->setCursor(Qt::PointingHandCursor);
        connect(m_play, &QPushButton::clicked, this, [this]() { emit playClicked(); });
        lay->addWidget(m_play);

        m_next = new QPushButton(QString::fromUtf8("⏭"));
        m_next->setObjectName("ctrlBtn");
        m_next->setFixedSize(36, 36);
        m_next->setCursor(Qt::PointingHandCursor);
        connect(m_next, &QPushButton::clicked, this, [this]() { emit nextClicked(); });
        lay->addWidget(m_next);

        m_mode = new QPushButton(QString::fromUtf8("🔁"));
        m_mode->setObjectName("ctrlBtn");
        m_mode->setFixedSize(36, 36);
        m_mode->setCursor(Qt::PointingHandCursor);
        connect(m_mode, &QPushButton::clicked, this, [this]() { emit modeClicked(); });
        lay->addWidget(m_mode);

        m_lyric = new QPushButton(QString::fromUtf8("🎵"));
        m_lyric->setObjectName("ctrlBtn");
        m_lyric->setFixedSize(36, 36);
        m_lyric->setCursor(Qt::PointingHandCursor);
        connect(m_lyric, &QPushButton::clicked, this, [this]() { emit lyricClicked(); });
        lay->addWidget(m_lyric);
    }

    /// 设置播放状态（true=播放中显示暂停图标）
    void setPlaying(bool playing)
    {
        m_play->setText(playing ? QString::fromUtf8("⏸") : QString::fromUtf8("▶"));
    }

    /// 设置播放模式（0=顺序 1=单曲循环 2=随机）
    void setMode(int mode)
    {
        static const char* kIcons[] = { "🔁", "🔂", "🔀" };
        m_mode->setText(QString::fromUtf8(kIcons[mode % 3]));
        // active 属性让 QSS 高亮非顺序模式
        m_mode->setProperty("active", mode != 0);
        if (auto* s = m_mode->style()) { s->unpolish(m_mode); s->polish(m_mode); }
    }

    /// 设置歌词按钮激活态
    void setLyricActive(bool on)
    {
        m_lyric->setProperty("active", on);
        if (auto* s = m_lyric->style()) { s->unpolish(m_lyric); s->polish(m_lyric); }
    }

signals:
    void prevClicked();
    void playClicked();
    void nextClicked();
    void modeClicked();
    void lyricClicked();

private:
    QPushButton* m_prev;
    QPushButton* m_play;
    QPushButton* m_next;
    QPushButton* m_mode;
    QPushButton* m_lyric;
};
