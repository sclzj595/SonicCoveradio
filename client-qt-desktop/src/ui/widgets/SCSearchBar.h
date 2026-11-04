#pragma once

#include <QWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QHBoxLayout>

/**
 * @brief 搜索框组件（SonicCoveradio 公共组件）
 *
 * 职责：
 *  - 统一搜索框样式（圆角胶囊 + 品牌渐变按钮）
 *  - 发射 searchRequested(text) 信号
 *  - 发射 textChanged(text) 信号供联想
 *
 * 用法：
 *  auto* bar = new SCSearchBar(parent);
 *  bar->setPlaceholder("搜索歌曲、歌手、专辑...");
 *  connect(bar, &SCSearchBar::searchRequested, this, [](const QString& s){ ... });
 */
class SCSearchBar : public QWidget
{
    Q_OBJECT
public:
    explicit SCSearchBar(QWidget* parent = nullptr)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_StyledBackground, true);
        auto* lay = new QHBoxLayout(this);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setSpacing(8);

        m_edit = new QLineEdit;
        m_edit->setObjectName("scSearchBar");
        m_edit->setFixedHeight(44);
        m_edit->setMinimumWidth(280);
        lay->addWidget(m_edit, 1);

        m_btn = new QPushButton(QString::fromUtf8("→"));
        m_btn->setObjectName("scSearchBtn");
        m_btn->setFixedSize(44, 44);
        m_btn->setCursor(Qt::PointingHandCursor);
        lay->addWidget(m_btn);

        connect(m_btn, &QPushButton::clicked, this, [this]() {
            emit searchRequested(m_edit->text().trimmed());
        });
        connect(m_edit, &QLineEdit::returnPressed, this, [this]() {
            emit searchRequested(m_edit->text().trimmed());
        });
        connect(m_edit, &QLineEdit::textChanged, this, &SCSearchBar::textChanged);
    }

    void setPlaceholder(const QString& p) { m_edit->setPlaceholderText(p); }
    QString text() const { return m_edit->text(); }
    void setText(const QString& t) { m_edit->setText(t); }
    void setFocusEdit() { m_edit->setFocus(); }

signals:
    void searchRequested(const QString& text);
    void textChanged(const QString& text);

private:
    QLineEdit* m_edit;
    QPushButton* m_btn;
};
