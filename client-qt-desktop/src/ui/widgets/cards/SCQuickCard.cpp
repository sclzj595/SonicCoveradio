#include "SCQuickCard.h"
#include "core/theme/ThemeManager.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSize>

namespace {
constexpr int kIconSize = 24;
constexpr int kIconBoxSize = 36;
}

SCQuickCard::SCQuickCard(ThemeManager* themeManager, QWidget* parent)
    : SCCard(parent)
    , m_themeManager(themeManager)
{
    setVariant(Variant::Glass);
    setCursor(Qt::PointingHandCursor);
    setProperty("isQuickCard", true);
    buildUi();
}

void SCQuickCard::buildUi()
{
    auto* lay = new QHBoxLayout(this);
    lay->setContentsMargins(12, 10, 12, 10);
    lay->setSpacing(10);

    m_iconLabel = new QLabel;
    m_iconLabel->setObjectName("cardIcon");
    m_iconLabel->setFixedSize(kIconBoxSize, kIconBoxSize);
    m_iconLabel->setAlignment(Qt::AlignCenter);
    m_iconLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    lay->addWidget(m_iconLabel);

    auto* infoCol = new QVBoxLayout;
    infoCol->setSpacing(2);
    m_labelLabel = new QLabel;
    m_labelLabel->setObjectName("cardLabel");
    m_labelLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);

    m_titleLabel = new QLabel;
    m_titleLabel->setObjectName("cardTitle");
    m_titleLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);

    m_subLabel = new QLabel;
    m_subLabel->setObjectName("cardSub");
    m_subLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);

    infoCol->addWidget(m_labelLabel);
    infoCol->addWidget(m_titleLabel);
    infoCol->addWidget(m_subLabel);
    lay->addLayout(infoCol, 1);
}

void SCQuickCard::setEntry(const QString& iconSvg, const QString& label,
                           const QString& title, const QString& sub, int pageIndex)
{
    m_labelLabel->setText(label);
    m_titleLabel->setText(title);
    m_subLabel->setText(sub);
    setProperty("pageIndex", pageIndex);

    if (m_themeManager) {
        QIcon icon = m_themeManager->svgIcon(iconSvg, QSize(kIconSize, kIconSize),
                                             m_themeManager->token("text"));
        QPixmap pm = icon.pixmap(QSize(kIconSize, kIconSize));
        if (!pm.isNull()) m_iconLabel->setPixmap(pm);
    }
}
