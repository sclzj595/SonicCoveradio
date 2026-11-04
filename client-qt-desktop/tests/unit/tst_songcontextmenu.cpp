#include <QtTest/QtTest>
#include <QSignalSpy>
#include <QAction>
#include <QMenu>
#include <QJsonObject>
#include "ui/menu/SongContextMenu.h"

/**
 * @brief SongContextMenu 单元测试
 *
 * 覆盖范围（对齐 docs/12_testing.md UI Components）：
 *  - Phase 2-4 信号发射正确性（QSignalSpy 验证）
 *  - 菜单结构：歌单上下文 vs 非上下文的 action 数量差异
 *  - Phase 3 收藏文案切换：liked=true → "取消收藏"，liked=false → "收藏"
 *  - Phase 3 歌单子菜单：空歌单列表显示"加载中..."，非空显示歌单名 + "新建歌单..."
 *  - Phase 4 "从当前歌单移除"仅在 inPlaylistContext=true 时显示
 *
 * 设计原则：
 *  - 菜单为纯 View 层，所有状态外部传入，测试无需 NetworkService/LikeService
 *  - QSignalSpy 验证信号参数（song JSON 完整传递）
 *  - 不调用 exec()（会阻塞），仅验证 rebuildActions 后的 actions() 结构
 */
class TestSongContextMenu : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    // ===== Phase 2: 播放控制信号 =====
    void testPlayRequestedSignal();
    void testInsertNextRequestedSignal();
    void testAppendToQueueRequestedSignal();

    // ===== Phase 3: 收藏信号 + 文案切换 =====
    void testLikeRequestedSignalNotLiked();
    void testLikeRequestedSignalLiked();
    void testLikeTextToggle();

    // ===== Phase 3: 添加到歌单子菜单 =====
    void testPlaylistSubmenuEmpty();
    void testPlaylistSubmenuWithPlaylists();
    void testAddToSpecificPlaylistSignal();
    void testCreatePlaylistSignal();

    // ===== Phase 4: 从歌单移除 =====
    void testRemoveFromPlaylistInContext();
    void testRemoveFromPlaylistNotInContext();
    void testRemoveFromPlaylistSignal();

    // ===== 菜单结构 =====
    void testActionCountInPlaylistContext();
    void testActionCountNotInPlaylistContext();

private:
    SongContextMenu* m_menu = nullptr;

    QJsonObject makeSong(qint64 musicId, const QString& name);
    QVector<SongContextMenu::PlaylistInfo> makePlaylists(int count);

    /// 辅助：找到菜单中文本匹配的 QAction 并触发
    void triggerActionByText(const QString& text);

    /// 辅助：找到子菜单中文本匹配的 QAction 并触发
    void triggerSubmenuActionByText(const QString& submenuTitle, const QString& actionText);
};

QJsonObject TestSongContextMenu::makeSong(qint64 musicId, const QString& name)
{
    QJsonObject song;
    song["musicId"] = musicId;
    song["name"] = name;
    song["artist"] = QString::fromUtf8("测试歌手");
    return song;
}

QVector<SongContextMenu::PlaylistInfo> TestSongContextMenu::makePlaylists(int count)
{
    QVector<SongContextMenu::PlaylistInfo> list;
    for (int i = 1; i <= count; ++i) {
        SongContextMenu::PlaylistInfo info;
        info.id = i * 100;
        info.name = QString::fromUtf8("歌单%1").arg(i);
        list.append(info);
    }
    return list;
}

void TestSongContextMenu::triggerActionByText(const QString& text)
{
    const auto acts = m_menu->actions();
    for (QAction* a : acts) {
        if (a->text() == text) {
            emit a->triggered();
            return;
        }
    }
    QVERIFY2(false, QString("Action not found: %1").arg(text).toUtf8().constData());
}

void TestSongContextMenu::triggerSubmenuActionByText(const QString& submenuTitle, const QString& actionText)
{
    const auto acts = m_menu->actions();
    for (QAction* a : acts) {
        if (a->text() == submenuTitle && a->menu()) {
            const auto subActs = a->menu()->actions();
            for (QAction* sa : subActs) {
                if (sa->text() == actionText) {
                    emit sa->triggered();
                    return;
                }
            }
        }
    }
    QVERIFY2(false, QString("Submenu action not found: %1 > %2").arg(submenuTitle).arg(actionText).toUtf8().constData());
}

void TestSongContextMenu::initTestCase()
{
    m_menu = new SongContextMenu(nullptr);
    QVERIFY(m_menu != nullptr);
    QCOMPARE(m_menu->objectName(), QString("songContextMenu"));
}

void TestSongContextMenu::cleanupTestCase()
{
    delete m_menu;
    m_menu = nullptr;
}

// ============================================================
// Phase 2: 播放控制信号
// ============================================================

void TestSongContextMenu::testPlayRequestedSignal()
{
    QJsonObject song = makeSong(1001, "测试歌曲");
    QVector<SongContextMenu::PlaylistInfo> playlists;

    // 调用 execForSong 会阻塞，所以直接调用 rebuildActions
    // 但 rebuildActions 是 private，需要通过 execForSong 间接测试
    // ★ 替代方案：使用 QMetaObject::invokeMethod 或将 rebuildActions 设为 friend
    // 这里采用验证 actions() 的方式：先 execForSong 在 offscreen 位置，立即关闭

    // 实际测试：验证信号发射
    QSignalSpy spy(m_menu, &SongContextMenu::playRequested);

    // 使用 QTimer 在 exec() 后立即关闭菜单
    QTimer::singleShot(0, m_menu, [this]() {
        // 找到"播放"action 并触发
        const auto acts = m_menu->actions();
        for (QAction* a : acts) {
            if (a->text() == QString::fromUtf8("播放")) {
                emit a->triggered();
                break;
            }
        }
        m_menu->close();
    });

    m_menu->execForSong(song, false, QPoint(-1000, -1000), false, playlists);

    QCOMPARE(spy.count(), 1);
    QJsonObject emitted = spy.at(0).at(0).toJsonObject();
    QCOMPARE(emitted["musicId"].toVariant().toLongLong(), qint64(1001));
    QCOMPARE(emitted["name"].toString(), QString("测试歌曲"));
}

void TestSongContextMenu::testInsertNextRequestedSignal()
{
    QJsonObject song = makeSong(2002, "下一首");
    QVector<SongContextMenu::PlaylistInfo> playlists;
    QSignalSpy spy(m_menu, &SongContextMenu::insertNextRequested);

    QTimer::singleShot(0, m_menu, [this]() {
        const auto acts = m_menu->actions();
        for (QAction* a : acts) {
            if (a->text() == QString::fromUtf8("下一首播放")) {
                emit a->triggered();
                break;
            }
        }
        m_menu->close();
    });

    m_menu->execForSong(song, false, QPoint(-1000, -1000), false, playlists);

    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toJsonObject()["musicId"].toVariant().toLongLong(), qint64(2002));
}

void TestSongContextMenu::testAppendToQueueRequestedSignal()
{
    QJsonObject song = makeSong(3003, "队尾曲");
    QVector<SongContextMenu::PlaylistInfo> playlists;
    QSignalSpy spy(m_menu, &SongContextMenu::appendToQueueRequested);

    QTimer::singleShot(0, m_menu, [this]() {
        const auto acts = m_menu->actions();
        for (QAction* a : acts) {
            if (a->text() == QString::fromUtf8("添加到播放队列末尾")) {
                emit a->triggered();
                break;
            }
        }
        m_menu->close();
    });

    m_menu->execForSong(song, false, QPoint(-1000, -1000), false, playlists);

    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toJsonObject()["musicId"].toVariant().toLongLong(), qint64(3003));
}

// ============================================================
// Phase 3: 收藏信号 + 文案切换
// ============================================================

void TestSongContextMenu::testLikeRequestedSignalNotLiked()
{
    QJsonObject song = makeSong(4004, "未收藏曲");
    QVector<SongContextMenu::PlaylistInfo> playlists;
    QSignalSpy spy(m_menu, &SongContextMenu::likeRequested);

    QTimer::singleShot(0, m_menu, [this]() {
        const auto acts = m_menu->actions();
        for (QAction* a : acts) {
            if (a->text() == QString::fromUtf8("收藏")) {
                emit a->triggered();
                break;
            }
        }
        m_menu->close();
    });

    m_menu->execForSong(song, false, QPoint(-1000, -1000), false, playlists);

    QCOMPARE(spy.count(), 1);
}

void TestSongContextMenu::testLikeRequestedSignalLiked()
{
    QJsonObject song = makeSong(5005, "已收藏曲");
    QVector<SongContextMenu::PlaylistInfo> playlists;
    QSignalSpy spy(m_menu, &SongContextMenu::likeRequested);

    QTimer::singleShot(0, m_menu, [this]() {
        const auto acts = m_menu->actions();
        for (QAction* a : acts) {
            if (a->text() == QString::fromUtf8("取消收藏")) {
                emit a->triggered();
                break;
            }
        }
        m_menu->close();
    });

    // liked=true → 菜单显示"取消收藏"
    m_menu->execForSong(song, false, QPoint(-1000, -1000), true, playlists);

    QCOMPARE(spy.count(), 1);
}

void TestSongContextMenu::testLikeTextToggle()
{
    QJsonObject song = makeSong(6006, "切换曲");
    QVector<SongContextMenu::PlaylistInfo> playlists;

    // liked=false → "收藏"
    QTimer::singleShot(0, m_menu, [this]() { m_menu->close(); });
    m_menu->execForSong(song, false, QPoint(-1000, -1000), false, playlists);

    bool foundCollect = false;
    for (QAction* a : m_menu->actions()) {
        if (a->text() == QString::fromUtf8("收藏")) {
            foundCollect = true;
            break;
        }
    }
    QVERIFY(foundCollect);

    // liked=true → "取消收藏"
    QTimer::singleShot(0, m_menu, [this]() { m_menu->close(); });
    m_menu->execForSong(song, false, QPoint(-1000, -1000), true, playlists);

    bool foundCancel = false;
    for (QAction* a : m_menu->actions()) {
        if (a->text() == QString::fromUtf8("取消收藏")) {
            foundCancel = true;
            break;
        }
    }
    QVERIFY(foundCancel);
}

// ============================================================
// Phase 3: 添加到歌单子菜单
// ============================================================

void TestSongContextMenu::testPlaylistSubmenuEmpty()
{
    QJsonObject song = makeSong(7007, "空歌单测试");
    QVector<SongContextMenu::PlaylistInfo> playlists;  // 空

    QTimer::singleShot(0, m_menu, [this]() { m_menu->close(); });
    m_menu->execForSong(song, false, QPoint(-1000, -1000), false, playlists);

    // 找到"添加到歌单..."子菜单
    QMenu* submenu = nullptr;
    for (QAction* a : m_menu->actions()) {
        if (a->text() == QString::fromUtf8("添加到歌单...") && a->menu()) {
            submenu = a->menu();
            break;
        }
    }
    QVERIFY(submenu != nullptr);

    // 空歌单应显示"（加载中...）"
    bool foundPlaceholder = false;
    for (QAction* a : submenu->actions()) {
        if (a->text() == QString::fromUtf8("（加载中...）")) {
            foundPlaceholder = true;
            QVERIFY(!a->isEnabled());  // 占位项应禁用
            break;
        }
    }
    QVERIFY(foundPlaceholder);
}

void TestSongContextMenu::testPlaylistSubmenuWithPlaylists()
{
    QJsonObject song = makeSong(8008, "歌单列表测试");
    QVector<SongContextMenu::PlaylistInfo> playlists = makePlaylists(3);

    QTimer::singleShot(0, m_menu, [this]() { m_menu->close(); });
    m_menu->execForSong(song, false, QPoint(-1000, -1000), false, playlists);

    QMenu* submenu = nullptr;
    for (QAction* a : m_menu->actions()) {
        if (a->text() == QString::fromUtf8("添加到歌单...") && a->menu()) {
            submenu = a->menu();
            break;
        }
    }
    QVERIFY(submenu != nullptr);

    // 验证 3 个歌单 + 分隔符 + "新建歌单..."
    bool foundP1 = false, foundP2 = false, foundP3 = false, foundCreate = false;
    for (QAction* a : submenu->actions()) {
        if (a->text() == QString::fromUtf8("歌单1")) foundP1 = true;
        if (a->text() == QString::fromUtf8("歌单2")) foundP2 = true;
        if (a->text() == QString::fromUtf8("歌单3")) foundP3 = true;
        if (a->text() == QString::fromUtf8("新建歌单...")) foundCreate = true;
    }
    QVERIFY(foundP1);
    QVERIFY(foundP2);
    QVERIFY(foundP3);
    QVERIFY(foundCreate);
}

void TestSongContextMenu::testAddToSpecificPlaylistSignal()
{
    QJsonObject song = makeSong(9009, "添加到指定歌单");
    QVector<SongContextMenu::PlaylistInfo> playlists = makePlaylists(1);
    QSignalSpy spy(m_menu, &SongContextMenu::addToSpecificPlaylistRequested);

    QTimer::singleShot(0, m_menu, [this]() {
        triggerSubmenuActionByText(QString::fromUtf8("添加到歌单..."), QString::fromUtf8("歌单1"));
        m_menu->close();
    });

    m_menu->execForSong(song, false, QPoint(-1000, -1000), false, playlists);

    QCOMPARE(spy.count(), 1);
    // 验证信号参数：(song, playlistId)
    QJsonObject emittedSong = spy.at(0).at(0).toJsonObject();
    qint64 emittedPlaylistId = spy.at(0).at(1).toLongLong();
    QCOMPARE(emittedSong["musicId"].toVariant().toLongLong(), qint64(9009));
    QCOMPARE(emittedPlaylistId, qint64(100));  // makePlaylists(1) → id=100
}

void TestSongContextMenu::testCreatePlaylistSignal()
{
    QJsonObject song = makeSong(1010, "新建歌单测试");
    QVector<SongContextMenu::PlaylistInfo> playlists;
    QSignalSpy spy(m_menu, &SongContextMenu::createPlaylistRequested);

    QTimer::singleShot(0, m_menu, [this]() {
        triggerSubmenuActionByText(QString::fromUtf8("添加到歌单..."), QString::fromUtf8("新建歌单..."));
        m_menu->close();
    });

    m_menu->execForSong(song, false, QPoint(-1000, -1000), false, playlists);

    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toJsonObject()["musicId"].toVariant().toLongLong(), qint64(1010));
}

// ============================================================
// Phase 4: 从歌单移除
// ============================================================

void TestSongContextMenu::testRemoveFromPlaylistInContext()
{
    QJsonObject song = makeSong(1111, "歌单上下文");
    QVector<SongContextMenu::PlaylistInfo> playlists;

    // inPlaylistContext=true → 应显示"从当前歌单移除"
    QTimer::singleShot(0, m_menu, [this]() { m_menu->close(); });
    m_menu->execForSong(song, true, QPoint(-1000, -1000), false, playlists);

    bool foundRemove = false;
    for (QAction* a : m_menu->actions()) {
        if (a->text() == QString::fromUtf8("从当前歌单移除")) {
            foundRemove = true;
            QVERIFY(a->isEnabled());
            break;
        }
    }
    QVERIFY(foundRemove);
}

void TestSongContextMenu::testRemoveFromPlaylistNotInContext()
{
    QJsonObject song = makeSong(1212, "非歌单上下文");
    QVector<SongContextMenu::PlaylistInfo> playlists;

    // inPlaylistContext=false → 不应显示"从当前歌单移除"
    QTimer::singleShot(0, m_menu, [this]() { m_menu->close(); });
    m_menu->execForSong(song, false, QPoint(-1000, -1000), false, playlists);

    for (QAction* a : m_menu->actions()) {
        QVERIFY2(a->text() != QString::fromUtf8("从当前歌单移除"),
                 "Remove from playlist should NOT appear in non-playlist context");
    }
}

void TestSongContextMenu::testRemoveFromPlaylistSignal()
{
    QJsonObject song = makeSong(1313, "移除信号测试");
    QVector<SongContextMenu::PlaylistInfo> playlists;
    QSignalSpy spy(m_menu, &SongContextMenu::removeFromPlaylistRequested);

    QTimer::singleShot(0, m_menu, [this]() {
        triggerActionByText(QString::fromUtf8("从当前歌单移除"));
        m_menu->close();
    });

    m_menu->execForSong(song, true, QPoint(-1000, -1000), false, playlists);

    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toJsonObject()["musicId"].toVariant().toLongLong(), qint64(1313));
}

// ============================================================
// 菜单结构
// ============================================================

void TestSongContextMenu::testActionCountInPlaylistContext()
{
    QJsonObject song = makeSong(1414, "结构测试");
    QVector<SongContextMenu::PlaylistInfo> playlists = makePlaylists(2);

    QTimer::singleShot(0, m_menu, [this]() { m_menu->close(); });
    m_menu->execForSong(song, true, QPoint(-1000, -1000), false, playlists);

    // 歌单上下文菜单应包含：
    // 播放 + 下一首播放 + 添加到队尾 + sep + 收藏 + 添加到歌单 + sep + 从当前歌单移除 + sep + 复制歌曲名
    // 非分隔符 action: 播放/下一首/队尾/收藏/添加到歌单/移除/复制 = 7
    int nonSeparatorActions = 0;
    for (QAction* a : m_menu->actions()) {
        if (!a->isSeparator()) ++nonSeparatorActions;
    }
    QCOMPARE(nonSeparatorActions, 7);
}

void TestSongContextMenu::testActionCountNotInPlaylistContext()
{
    QJsonObject song = makeSong(1515, "非上下文结构");
    QVector<SongContextMenu::PlaylistInfo> playlists = makePlaylists(2);

    QTimer::singleShot(0, m_menu, [this]() { m_menu->close(); });
    m_menu->execForSong(song, false, QPoint(-1000, -1000), false, playlists);

    // 非歌单上下文：不包含"从当前歌单移除" → 6 个非分隔符 action
    int nonSeparatorActions = 0;
    for (QAction* a : m_menu->actions()) {
        if (!a->isSeparator()) ++nonSeparatorActions;
    }
    QCOMPARE(nonSeparatorActions, 6);
}

QTEST_MAIN(TestSongContextMenu)
#include "tst_songcontextmenu.moc"
