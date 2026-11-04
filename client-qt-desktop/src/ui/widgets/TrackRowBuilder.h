#pragma once

#include <QWidget>
#include <QListWidget>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPixmap>
#include <QPointer>
#include <QPropertyAnimation>
#include <QAbstractAnimation>
#include <QGraphicsOpacityEffect>
#include "core/image/ImageLoader.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

/**
 * @brief 曲目行构建器（DRY：HistoryWidget 与 LikesWidget 共用）
 *
 * 将 QJsonArray 数据填充到 QListWidget，每行包含：
 *  序号 | 封面 | 歌名+歌手 | 时长
 *
 * @note ★ 防串图机制：cover label 通过 property("coverUrl") 存储 URL，回调时校验
 * @note 使用 QPointer<QLabel> 防止悬空指针
 * @note 封面加载完成后有淡入动画（300ms，opacity 0.3→1.0）
 */
inline void buildTrackRows(QListWidget* list, const QJsonArray& data, int maxCount,
                           ImageLoader* imageLoader = nullptr)
{
    list->clear();
    for (int i = 0; i < data.size() && i < maxCount; ++i) {
        QJsonObject s = data[i].toObject();

        auto* row = new QWidget;
        row->setObjectName("trackRow");
        auto* rl = new QHBoxLayout(row);
        rl->setContentsMargins(14, 8, 14, 8);
        rl->setSpacing(12);

        auto* num = new QLabel(QString::number(i + 1));
        num->setObjectName("trackNum");
        num->setFixedWidth(24);
        num->setAlignment(Qt::AlignCenter);
        num->setProperty("active", false);
        rl->addWidget(num);

        auto* cover = new QLabel;
        cover->setObjectName("trackCover");
        cover->setFixedSize(48, 48);
        cover->setAlignment(Qt::AlignCenter);

        QString coverUrl = s["cover"].toString();
        cover->setProperty("coverUrl", coverUrl);
        if (!coverUrl.isEmpty() && imageLoader) {
            QPointer<QLabel> coverPtr(cover);
            imageLoader->loadCover(coverUrl, [coverPtr, coverUrl](const QPixmap& pix) {
                if (!coverPtr) return;
                if (coverPtr->property("coverUrl").toString() != coverUrl) return;
                if (!pix.isNull()) {
                    coverPtr->setPixmap(
                        pix.scaled(48, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation));
                    auto* opacityEff = new QGraphicsOpacityEffect(coverPtr.data());
                    opacityEff->setOpacity(0.3);
                    coverPtr->setGraphicsEffect(opacityEff);
                    QPropertyAnimation* anim = new QPropertyAnimation(opacityEff, "opacity");
                    anim->setDuration(300);
                    anim->setStartValue(0.3);
                    anim->setEndValue(1.0);
                    anim->start(QAbstractAnimation::DeleteWhenStopped);
                }
            }, 48);
        } else {
            cover->setText(QString::fromUtf8("\xE2\x99\xAB"));
            cover->setStyleSheet("color: rgba(255,255,255,0.25); font-size: 20px;");
        }
        cover->setStyleSheet("QLabel#trackCover { border-radius: 8px; background: qlineargradient(x1:0 y1:0, x2:1 y2:1, stop:0 rgba(255,107,53,0.15), stop:1 rgba(168,85,247,0.15)); }");
        cover->setAttribute(Qt::WA_TranslucentBackground);
        rl->addWidget(cover);

        auto* info = new QVBoxLayout;
        info->setSpacing(4);
        auto* name = new QLabel(
            s["name"].toString(QString::fromUtf8("\u672A\u77E5")));  // "未知"
        name->setObjectName("trackName");
        info->addWidget(name);
        auto* artist = new QLabel(s["artist"].toString(""));
        artist->setObjectName("trackArtist");
        info->addWidget(artist);
        rl->addLayout(info, 1);

        int dur = s["duration"].toInt();
        auto* durLbl = new QLabel(
            dur > 0 ? QString("%1:%2")
                           .arg(dur / 60000, 1)
                           .arg((dur / 1000) % 60, 2, 10, QChar('0'))
                    : QString());
        durLbl->setObjectName("trackDuration");
        durLbl->setFixedWidth(42);
        durLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        rl->addWidget(durLbl);

        auto* item = new QListWidgetItem(list);
        item->setSizeHint(QSize(0, 68));
        list->setItemWidget(item, row);
    }
}
