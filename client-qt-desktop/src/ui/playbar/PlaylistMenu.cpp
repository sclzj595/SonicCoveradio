#include "PlaylistMenu.h"
#include "core/image/ImageLoader.h"
#include "core/theme/ThemeManager.h"
#include "ui/widgets/SCGlassWidget.h"
#include "utils/Logger.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QListWidgetItem>
#include <QWidgetAction>
#include <QPushButton>
#include <QLabel>
#include <QDebug>
#include <QResizeEvent>
#include <QContextMenuEvent>
#include <QMouseEvent>
#include <QMenu>
#include <QAction>
#include <QFontMetrics>
#include <QApplication>
#include <QClipboard>

// ============================================================
// PlaylistTrackRow —— 单个曲目行
// ============================================================

PlaylistTrackRow::PlaylistTrackRow(int index, const QJsonObject& song, bool isCurrent, QWidget* parent)
    : QWidget(parent)
    , m_index(index)
    , m_songName(song["name"].toString(QString::fromUtf8("未知歌曲")))
    , m_artistName(song["artist"].toString(QString::fromUtf8("未知歌手")))
    , m_isCurrent(isCurrent)
{
    setObjectName("playlistRow");
    setAttribute(Qt::WA_Hover);

    int dur = song["duration"].toInt();
    if (dur > 0) {
        m_duration = QString("%1:%2").arg(dur / 60000, 1).arg((dur / 1000) % 60, 2, 10, QChar('0'));
    }

    m_rootLayout = new QHBoxLayout(this);
    m_rootLayout->setContentsMargins(16, 10, 16, 10);
    m_rootLayout->setSpacing(10);

    // 序号（右对齐，对标 Vue track-num）
    m_numLabel = new QLabel(QString::number(index + 1));
    m_numLabel->setObjectName("playlistNum");
    m_numLabel->setFixedWidth(24);
    m_numLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_numLabel->setStyleSheet(QStringLiteral("color: rgba(255,255,255,0.4); font-size: 12px;"));
    m_rootLayout->addWidget(m_numLabel);

    // 信息列（歌名 + 歌手，自适应宽度）
    m_infoLayout = new QVBoxLayout;
    m_infoLayout->setSpacing(2);
    m_infoLayout->setContentsMargins(0, 0, 0, 0);

    m_nameLabel = new QLabel(m_songName);
    m_nameLabel->setObjectName("playlistName");
    m_nameLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_nameLabel->setMinimumWidth(0);
    m_nameLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_nameLabel->setStyleSheet(m_isCurrent
        ? QStringLiteral("color: #FF6B35; font-size: 13px; font-weight: 500;")
        : QStringLiteral("color: rgba(255,255,255,0.9); font-size: 13px;"));
    m_infoLayout->addWidget(m_nameLabel);

    m_artistLabel = new QLabel(m_artistName);
    m_artistLabel->setObjectName("playlistArtist");
    m_artistLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_artistLabel->setMinimumWidth(0);
    m_artistLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_artistLabel->setStyleSheet(QStringLiteral("color: rgba(255,255,255,0.4); font-size: 11px;"));
    m_infoLayout->addWidget(m_artistLabel);

    m_rootLayout->addLayout(m_infoLayout, 1);

    // 时长
    m_timeLabel = new QLabel(m_duration);
    m_timeLabel->setObjectName("playlistTime");
    m_timeLabel->setFixedWidth(42);
    m_timeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_timeLabel->setStyleSheet(QStringLiteral("color: rgba(255,255,255,0.4); font-size: 12px;"));
    m_rootLayout->addWidget(m_timeLabel);

    setCursor(Qt::PointingHandCursor);
}

void PlaylistTrackRow::setCurrent(bool isCurrent)
{
    if (m_isCurrent == isCurrent) return;
    m_isCurrent = isCurrent;
    m_nameLabel->setStyleSheet(m_isCurrent
        ? QStringLiteral("color: #FF6B35; font-size: 13px; font-weight: 500;")
        : QStringLiteral("color: rgba(255,255,255,0.9); font-size: 13px;"));
}

void PlaylistTrackRow::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    updateElidedText();
}

void PlaylistTrackRow::updateElidedText()
{
    int infoWidth = width()
        - m_rootLayout->contentsMargins().left()
        - m_rootLayout->contentsMargins().right()
        - m_numLabel->width()
        - m_rootLayout->spacing() * 2
        - m_timeLabel->width();

    if (infoWidth < 20) return;

    QFontMetrics nameFm(m_nameLabel->font());
    QFontMetrics artistFm(m_artistLabel->font());
    m_nameLabel->setText(nameFm.elidedText(m_songName, Qt::ElideRight, infoWidth));
    m_artistLabel->setText(artistFm.elidedText(m_artistName, Qt::ElideRight, infoWidth));
}

void PlaylistTrackRow::contextMenuEvent(QContextMenuEvent* event)
{
    QMenu menu(this);
    menu.setWindowFlag(Qt::FramelessWindowHint);
    menu.setAttribute(Qt::WA_TranslucentBackground, false);
    menu.setStyleSheet(QStringLiteral(
        "QMenu {"
        "   background: rgba(28, 28, 36, 0.96);"
        "   border: 1px solid rgba(255,255,255,0.08);"
        "   border-radius: 8px;"
        "   padding: 6px;"
        "   color: rgba(255,255,255,0.85);"
        "   font-size: 13px;"
        "}"
        "QMenu::item {"
        "   padding: 8px 20px 8px 14px;"
        "   border-radius: 6px;"
        "   min-width: 160px;"
        "}"
        "QMenu::item:selected {"
        "   background: rgba(255, 107, 53, 0.15);"
        "   color: #FF6B35;"
        "}"
        "QMenu::separator {"
        "   height: 1px;"
        "   background: rgba(255,255,255,0.06);"
        "   margin: 4px 8px;"
        "}"
    ));

    QAction* playAct = menu.addAction(QString::fromUtf8("播放"));
    connect(playAct, &QAction::triggered, this, [this]() { emit playRequested(m_index); });

    QAction* nextAct = menu.addAction(QString::fromUtf8("下一首播放"));
    connect(nextAct, &QAction::triggered, this, [this]() { emit playRequested(m_index); });

    menu.addSeparator();

    QAction* likeAct = menu.addAction(QString::fromUtf8("收藏"));
    connect(likeAct, &QAction::triggered, this, [this]() { emit likeRequested(m_index); });

    menu.addSeparator();

    QAction* removeAct = menu.addAction(QString::fromUtf8("从播放列表移除"));
    connect(removeAct, &QAction::triggered, this, [this]() { emit removeRequested(m_index); });

    menu.addSeparator();

    QAction* copyAct = menu.addAction(QString::fromUtf8("复制歌曲名"));
    connect(copyAct, &QAction::triggered, this, [this]() {
        QApplication::clipboard()->setText(m_songName);
        emit copyNameRequested(m_index);
    });

    menu.exec(event->globalPos());
}

void PlaylistTrackRow::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        emit playRequested(m_index);
    }
    QWidget::mouseDoubleClickEvent(event);
}

// ============================================================
// PlaylistMenu
// ============================================================

PlaylistMenu::PlaylistMenu(ImageLoader* imageLoader, ThemeManager* themeManager, QWidget* parent)
    : QMenu(parent)
    , m_currentIndex(-1)
    , m_imageLoader(imageLoader)
    , m_themeManager(themeManager)
{
    setObjectName("playlistMenu");

    QWidget* content = new SCGlassWidget(this);
    content->setObjectName("playlistMenuContent");
    QVBoxLayout* layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // ── 标题栏（对标 Vue dropdown-header）──
    QHBoxLayout* header = new QHBoxLayout;
    header->setContentsMargins(16, 12, 16, 12);

    QLabel* title = new QLabel(QString::fromUtf8("播放列表"));
    title->setObjectName("playlistMenuTitle");
    title->setStyleSheet(QStringLiteral("color: rgba(255,255,255,0.9); font-size: 14px; font-weight: 600;"));
    header->addWidget(title);

    header->addStretch();

    m_countLabel = new QLabel(QString::fromUtf8("0 首"));
    m_countLabel->setObjectName("playlistMenuCount");
    m_countLabel->setStyleSheet(QStringLiteral("color: rgba(255,255,255,0.4); font-size: 12px;"));
    header->addWidget(m_countLabel);

    QPushButton* clearBtn = new QPushButton(QString::fromUtf8("清空"));
    clearBtn->setObjectName("playlistMenuClearBtn");
    clearBtn->setCursor(Qt::PointingHandCursor);
    clearBtn->setFlat(true);
    clearBtn->setStyleSheet(QStringLiteral(
        "QPushButton { color: rgba(255,255,255,0.4); font-size: 12px; padding: 4px 10px;"
        " border: 1px solid rgba(255,255,255,0.1); border-radius: 12px; background: transparent; }"
        "QPushButton:hover { color: rgba(255,255,255,0.7); border-color: rgba(255,255,255,0.2); }"
    ));
    connect(clearBtn, &QPushButton::clicked, this, [this]() { emit clearQueue(); });
    header->addWidget(clearBtn);

    layout->addLayout(header);

    // ── 分隔线 ──
    QWidget* sep = new QWidget;
    sep->setObjectName("playlistMenuSep");
    sep->setFixedHeight(1);
    sep->setStyleSheet(QStringLiteral("background: rgba(255,255,255,0.06);"));
    layout->addWidget(sep);

    // ── 歌曲列表（对标 Vue dropdown-list）──
    m_listWidget = new QListWidget(this);
    m_listWidget->setObjectName("playlistList");
    m_listWidget->setFixedWidth(340);
    m_listWidget->setFixedHeight(340);
    m_listWidget->setSpacing(0);
    m_listWidget->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_listWidget->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_listWidget->setSelectionMode(QAbstractItemView::NoSelection);
    m_listWidget->setFocusPolicy(Qt::NoFocus);
    m_listWidget->setStyleSheet(QStringLiteral(
        "QListWidget { background: transparent; border: none; }"
        "QListWidget::item { padding: 0px; }"
        "QListWidget::item:hover { background: rgba(255,255,255,0.04); }"
        "QScrollBar:vertical { width: 4px; background: transparent; margin: 4px 0; }"
        "QScrollBar::handle:vertical { background: rgba(255,255,255,0.15); border-radius: 2px; min-height: 40px; }"
        "QScrollBar::handle:vertical:hover { background: rgba(255,255,255,0.25); }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }"
    ));
    layout->addWidget(m_listWidget, 1);

    connect(m_listWidget, &QListWidget::itemClicked, this, &PlaylistMenu::onItemClicked);

    QWidgetAction* widgetAction = new QWidgetAction(this);
    widgetAction->setDefaultWidget(content);
    addAction(widgetAction);
}

void PlaylistMenu::setTracks(const QJsonArray& tracks, int currentIndex)
{
    m_currentIndex = currentIndex;
    m_listWidget->clear();

    m_countLabel->setText(QString::fromUtf8("%1 首").arg(tracks.size()));

    for (int i = 0; i < tracks.size(); ++i) {
        QJsonObject song = tracks[i].toObject();
        auto* row = new PlaylistTrackRow(i, song, i == currentIndex);
        connect(row, &PlaylistTrackRow::playRequested, this, [this](int idx) {
            emit trackSelected(idx);
            close();
        });
        connect(row, &PlaylistTrackRow::removeRequested, this, [this](int idx) {
            emit removeTrack(idx);
        });
        connect(row, &PlaylistTrackRow::likeRequested, this, [this](int idx) {
            emit likeTrack(idx);
        });

        QListWidgetItem* item = new QListWidgetItem;
        item->setSizeHint(QSize(0, 52));
        item->setData(Qt::UserRole, i);
        item->setToolTip(QString("%1 - %2").arg(row->songName(), row->artistName()));

        m_listWidget->addItem(item);
        m_listWidget->setItemWidget(item, row);
    }

    if (currentIndex >= 0 && currentIndex < tracks.size()) {
        m_listWidget->scrollToItem(m_listWidget->item(currentIndex), QListWidget::PositionAtCenter);
    }
}

void PlaylistMenu::onItemClicked(QListWidgetItem* item)
{
    int index = item->data(Qt::UserRole).toInt();
    emit trackSelected(index);
    close();
}
