#include "SongContextMenu.h"
#include "utils/Logger.hpp"

#include <QApplication>
#include <QClipboard>
#include <QAction>
#include <QMenu>

SongContextMenu::SongContextMenu(QWidget* parent)
    : QMenu(parent)
{
    setObjectName("songContextMenu");
    // ★ D-4-B 完整实现：QSS 由 ThemeManager 全局注入（res/theme/theme-*.qss 中的
    //   QMenu#songContextMenu 段），通过 objectName 匹配自动应用。
    //   主题切换时 ThemeManager::refreshTopWidgets() 会 unpolish/polish 所有 widget，
    //   本菜单无需手动监听 themeChanged —— 避免冗余连接与潜在重入。
    //   无需 setWindowFlag(Qt::FramelessWindowHint)：QSS border-radius 已定义圆角，
    //   FramelessWindowHint 会破坏原生弹出动画与焦点管理。
}

void SongContextMenu::execForSong(const QJsonObject& song, bool inPlaylistContext,
                                  const QPoint& pos, bool liked,
                                  const QVector<PlaylistInfo>& playlists)
{
    rebuildActions(song, inPlaylistContext, liked, playlists);
    exec(pos);
}

void SongContextMenu::rebuildActions(const QJsonObject& song, bool inPlaylistContext,
                                     bool liked, const QVector<PlaylistInfo>& playlists)
{
    // ★ D-001 修复：QMenu::clear() 不会删除 addMenu() 创建的子菜单（Qt 6.5.3 源码验证），
    //   每次右键重建都会泄漏一个子菜单 QMenu 及其所有子 actions。
    //   先显式删除直接子菜单（子菜单的 menuAction 和其内 actions 均为子菜单的子对象，
    //   会被 Qt 子对象机制递归删除），再 clear() 清除一级 action 列表。
    qDeleteAll(findChildren<QMenu*>(QString(), Qt::FindDirectChildrenOnly));
    clear();  // 清空上次的动作

    const QString songName = song["name"].toString(QString::fromUtf8("未知歌曲"));

    // ===== 播放控制组 =====
    QAction* playAct = addAction(QString::fromUtf8("播放"));
    connect(playAct, &QAction::triggered, this, [this, song]() {
        emit playRequested(song);
    });

    QAction* insertNextAct = addAction(QString::fromUtf8("下一首播放"));
    connect(insertNextAct, &QAction::triggered, this, [this, song]() {
        emit insertNextRequested(song);
    });

    QAction* appendAct = addAction(QString::fromUtf8("添加到播放队列末尾"));
    connect(appendAct, &QAction::triggered, this, [this, song]() {
        emit appendToQueueRequested(song);
    });

    addSeparator();

    // ===== 收藏组（Phase 3：按 liked 状态切换文案） =====
    // ★ 设计决策：菜单只显示当前状态的反向操作（"收藏"或"取消收藏"），
    //   不在菜单内做状态反转 —— 外部 likeRequested 接收方负责读取缓存、调用 toggleLike。
    //   这保证菜单作为纯 View 层，不持有领域状态反转逻辑。
    QAction* likeAct = addAction(liked ? QString::fromUtf8("取消收藏") : QString::fromUtf8("收藏"));
    connect(likeAct, &QAction::triggered, this, [this, song]() {
        emit likeRequested(song);
    });

    // ===== 添加到歌单子菜单（Phase 3：嵌套 QMenu） =====
    // ★ 行业惯例：网易云/QQ 音乐均采用嵌套子菜单展示歌单列表
    //   嵌套菜单避免一级菜单过长，符合 Hick's Law（选项分块降低决策成本）
    QMenu* playlistMenu = addMenu(QString::fromUtf8("添加到歌单..."));

    if (playlists.isEmpty()) {
        // 缓存未就绪：显示占位（外部应异步预加载，下次右键时填充）
        QAction* placeholder = playlistMenu->addAction(QString::fromUtf8("（加载中...）"));
        placeholder->setEnabled(false);
    } else {
        // 列出每个歌单（D-8-B：仅显示歌单名称，不显示缩略图）
        for (const auto& info : playlists) {
            if (info.id <= 0 || info.name.isEmpty()) continue;
            QAction* act = playlistMenu->addAction(info.name);
            connect(act, &QAction::triggered, this, [this, song, playlistId = info.id]() {
                emit addToSpecificPlaylistRequested(song, playlistId);
            });
        }
    }

    // 子菜单末尾：新建歌单（始终可用）
    playlistMenu->addSeparator();
    QAction* createNewAct = playlistMenu->addAction(QString::fromUtf8("新建歌单..."));
    connect(createNewAct, &QAction::triggered, this, [this, song]() {
        emit createPlaylistRequested(song);
    });

    // ===== 歌单上下文专属：从歌单移除（Phase 4 接入） =====
    if (inPlaylistContext) {
        addSeparator();
        QAction* removeFromPlaylistAct = addAction(QString::fromUtf8("从当前歌单移除"));
        connect(removeFromPlaylistAct, &QAction::triggered, this, [this, song]() {
            emit removeFromPlaylistRequested(song);
        });
    }

    addSeparator();

    // ===== 复制歌曲名（自包含，无需通知外部） =====
    QAction* copyAct = addAction(QString::fromUtf8("复制歌曲名"));
    connect(copyAct, &QAction::triggered, this, [songName]() {
        QApplication::clipboard()->setText(songName);
    });
}
