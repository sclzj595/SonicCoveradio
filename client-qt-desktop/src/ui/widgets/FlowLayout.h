#pragma once

#include <QLayout>
#include <QRect>
#include <QStyle>

/**
 * @brief 流式布局（响应式网格）
 *
 * 职责：
 *  - 自动换行的网格布局，根据容器宽度调整列数
 *  - 支持水平/垂直间距设置
 *  - 所有子项宽度一致（取最大宽度）
 *
 * 适配场景：歌单列表页的卡片网格布局
 */
class FlowLayout : public QLayout
{
    Q_OBJECT

public:
    explicit FlowLayout(QWidget* parent = nullptr);
    explicit FlowLayout(int spacing, QWidget* parent = nullptr);
    ~FlowLayout() override;

    void addItem(QLayoutItem* item) override;
    int count() const override;
    QLayoutItem* itemAt(int index) const override;
    QLayoutItem* takeAt(int index) override;

    Qt::Orientations expandingDirections() const override;
    bool hasHeightForWidth() const override;
    int heightForWidth(int width) const override;
    void setGeometry(const QRect& rect) override;
    QSize sizeHint() const override;

    void setSpacing(int spacing);
    int spacing() const;

private:
    int doLayout(const QRect& rect, bool testOnly) const;

    QList<QLayoutItem*> m_items;
    int m_spacing;
};
