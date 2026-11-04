#pragma once

#include <QWidget>
#include <QLabel>
#include <QPushButton>
#include <QHBoxLayout>

/**
 * @brief 区块标题组件（SonicCoveradio 公共组件）
 *
 * 职责：
 *  - 统一区块标题样式：主标题 + 可选"查看更多"链接
 *  - 发射 moreClicked() 信号
 *
 * 用法：
 *  auto* title = new SCSectionTitle("推荐歌单", true, parent);
 *  connect(title, &SCSectionTitle::moreClicked, this, [](){ ... });
 */
class SCSectionTitle : public QWidget
{
    Q_OBJECT
public:
    explicit SCSectionTitle(const QString& text, bool showMore = false, QWidget* parent = nullptr)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_StyledBackground, true);
        auto* lay = new QHBoxLayout(this);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setSpacing(8);

        // ★ 修复独立窗口 Bug：所有子控件必须传递 parent
        m_label = new QLabel(text, this);
        m_label->setObjectName("scSectionTitle");
        m_label->setWordWrap(false);
        m_label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_label->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        // ★ 修复：确保文本有足够渲染空间，防止极端压缩下被父容器裁剪
        QFontMetrics fm(m_label->font());
        m_label->setMinimumWidth(fm.horizontalAdvance(text) + 4);
        lay->addWidget(m_label);
        lay->addStretch();

        if (showMore) {
            m_more = new QPushButton(QString::fromUtf8("查看更多 →"), this);
            m_more->setObjectName("scSectionMore");
            m_more->setCursor(Qt::PointingHandCursor);
            connect(m_more, &QPushButton::clicked, this, [this]() { emit moreClicked(); });
            lay->addWidget(m_more);
        }
    }

    void setTitle(const QString& text) { m_label->setText(text); }
    QString title() const { return m_label->text(); }

signals:
    void moreClicked();

private:
    QLabel* m_label;
    QPushButton* m_more = nullptr;
};
