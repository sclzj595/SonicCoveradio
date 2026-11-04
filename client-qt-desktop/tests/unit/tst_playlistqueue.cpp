#include <QtTest/QtTest>
#include "domain/PlaylistQueue.h"
#include "domain/PlaybackModels.h"

/**
 * @brief PlaylistQueue 单元测试
 *
 * 覆盖范围（对齐 docs/12_testing.md Domain >70%）：
 *  - Phase 1 新增 insertAfterCurrent() 的 D-2-C 去重策略
 *  - findSong / setQueue / setSingle / removeAt 基础逻辑
 *  - nextIndex / prevIndex 播放模式计算
 *
 * D-2-C 去重策略验证：
 *  - 新歌插入 → 返回 false（无 Toast）
 *  - 已在队列中且非当前曲/非下一首 → 移动位置，返回 true（Toast "已移动"）
 *  - 已是当前曲 → 返回 false（无操作）
 *  - 已在下一首位置 → 返回 false（无操作）
 *  - 空队列 → 追加 + 设为当前，返回 false
 */
class TestPlaylistQueue : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    // ===== 基础操作 =====
    void testSetQueue();
    void testSetSingle();
    void testAppend();
    void testClear();
    void testFindSong();
    void testRemoveAt();

    // ===== Phase 1: insertAfterCurrent (D-2-C 去重) =====
    void testInsertAfterCurrentNewSong();
    void testInsertAfterCurrentEmptyQueue();
    void testInsertAfterCurrentDedupMove();
    void testInsertAfterCurrentAlreadyCurrent();
    void testInsertAfterCurrentAlreadyNext();
    void testInsertAfterCurrentConsistency();

    // ===== 播放模式 =====
    void testNextIndexSequential();
    void testNextIndexSingleLoop();
    void testPrevIndexSequential();

private:
    PlaylistQueue m_queue;

    Song makeSong(qint64 musicId, const QString& name);
};

Song TestPlaylistQueue::makeSong(qint64 musicId, const QString& name)
{
    Song song;
    song.musicId = musicId;
    song.name = name;
    song.artist = QString::fromUtf8("测试歌手");
    return song;
}

void TestPlaylistQueue::initTestCase()
{
    QVERIFY(m_queue.isEmpty());
}

void TestPlaylistQueue::cleanupTestCase()
{
    m_queue.clear();
}

void TestPlaylistQueue::testSetQueue()
{
    QVector<Song> tracks;
    tracks.append(makeSong(1, "A"));
    tracks.append(makeSong(2, "B"));
    tracks.append(makeSong(3, "C"));

    m_queue.setQueue(tracks, 1);  // 定位到第二首
    QCOMPARE(m_queue.size(), 3);
    QCOMPARE(m_queue.currentIndex(), 1);
    QCOMPARE(m_queue.current().musicId, qint64(2));
}

void TestPlaylistQueue::testSetSingle()
{
    m_queue.clear();
    m_queue.setSingle(makeSong(100, "单曲"));
    QCOMPARE(m_queue.size(), 1);
    QCOMPARE(m_queue.currentIndex(), 0);
    QCOMPARE(m_queue.current().musicId, qint64(100));

    // 再次 setSingle 同一首 → 不清空，只定位
    m_queue.append(makeSong(200, "B"));
    m_queue.setSingle(makeSong(100, "单曲"));
    QCOMPARE(m_queue.size(), 2);
    QCOMPARE(m_queue.currentIndex(), 0);
}

void TestPlaylistQueue::testAppend()
{
    m_queue.clear();
    m_queue.append(makeSong(1, "A"));
    m_queue.append(makeSong(2, "B"));
    QCOMPARE(m_queue.size(), 2);
}

void TestPlaylistQueue::testClear()
{
    m_queue.setSingle(makeSong(1, "A"));
    m_queue.clear();
    QVERIFY(m_queue.isEmpty());
    QCOMPARE(m_queue.currentIndex(), -1);
}

void TestPlaylistQueue::testFindSong()
{
    QVector<Song> tracks;
    tracks.append(makeSong(10, "A"));
    tracks.append(makeSong(20, "B"));
    tracks.append(makeSong(30, "C"));
    m_queue.setQueue(tracks, 0);

    QCOMPARE(m_queue.findSong(20), 1);
    QCOMPARE(m_queue.findSong(10), 0);
    QCOMPARE(m_queue.findSong(30), 2);
    QCOMPARE(m_queue.findSong(999), -1);  // 不存在
}

void TestPlaylistQueue::testRemoveAt()
{
    QVector<Song> tracks;
    tracks.append(makeSong(1, "A"));
    tracks.append(makeSong(2, "B"));
    tracks.append(makeSong(3, "C"));
    m_queue.setQueue(tracks, 1);  // 当前指向 B(索引1)

    // 移除当前曲 → 索引应修正到同一位置（现在是 C）
    m_queue.removeAt(1);
    QCOMPARE(m_queue.size(), 2);
    QCOMPARE(m_queue.currentIndex(), 1);
    QCOMPARE(m_queue.current().musicId, qint64(3));

    // 移除当前曲之前的 → 索引应前移
    m_queue.setQueue(tracks, 2);  // 当前指向 C(索引2)
    m_queue.removeAt(0);  // 移除 A
    QCOMPARE(m_queue.currentIndex(), 1);  // 索引从 2 减到 1
}

// ============================================================
// Phase 1: insertAfterCurrent (D-2-C 去重策略)
// ============================================================

void TestPlaylistQueue::testInsertAfterCurrentNewSong()
{
    m_queue.clear();
    QVector<Song> tracks;
    tracks.append(makeSong(1, "A"));
    tracks.append(makeSong(2, "B"));
    tracks.append(makeSong(3, "C"));
    m_queue.setQueue(tracks, 1);  // 当前 = B(索引1)

    // 插入新歌 D → 应在索引2（当前曲之后）
    bool moved = m_queue.insertAfterCurrent(makeSong(4, "D"));
    QVERIFY(!moved);  // 新歌，无移动
    QCOMPARE(m_queue.size(), 4);
    QCOMPARE(m_queue.currentIndex(), 1);
    QCOMPARE(m_queue.tracks()[2].musicId, qint64(4));  // D 在 B 之后
    QCOMPARE(m_queue.tracks()[3].musicId, qint64(3));  // C 后移
}

void TestPlaylistQueue::testInsertAfterCurrentEmptyQueue()
{
    m_queue.clear();
    QVERIFY(m_queue.isEmpty());

    // 空队列 → 追加并设为当前
    bool moved = m_queue.insertAfterCurrent(makeSong(50, "孤歌"));
    QVERIFY(!moved);
    QCOMPARE(m_queue.size(), 1);
    QCOMPARE(m_queue.currentIndex(), 0);
    QCOMPARE(m_queue.current().musicId, qint64(50));
}

void TestPlaylistQueue::testInsertAfterCurrentDedupMove()
{
    m_queue.clear();
    QVector<Song> tracks;
    tracks.append(makeSong(1, "A"));   // 索引0
    tracks.append(makeSong(2, "B"));   // 索引1 (当前)
    tracks.append(makeSong(3, "C"));   // 索引2
    tracks.append(makeSong(4, "D"));   // 索引3
    m_queue.setQueue(tracks, 1);  // 当前 = B

    // D(索引3) 已在队列中 → 移动到当前曲之后(索引2)
    bool moved = m_queue.insertAfterCurrent(makeSong(4, "D"));
    QVERIFY(moved);  // 发生了移动，应触发 Toast
    QCOMPARE(m_queue.size(), 4);  // 大小不变（去重移动，非新增）
    QCOMPARE(m_queue.currentIndex(), 1);
    QCOMPARE(m_queue.tracks()[2].musicId, qint64(4));  // D 现在在 B 之后
}

void TestPlaylistQueue::testInsertAfterCurrentAlreadyCurrent()
{
    m_queue.clear();
    QVector<Song> tracks;
    tracks.append(makeSong(1, "A"));
    tracks.append(makeSong(2, "B"));
    m_queue.setQueue(tracks, 0);  // 当前 = A

    // 插入当前曲 A → 无操作
    bool moved = m_queue.insertAfterCurrent(makeSong(1, "A"));
    QVERIFY(!moved);
    QCOMPARE(m_queue.size(), 2);
    QCOMPARE(m_queue.currentIndex(), 0);
}

void TestPlaylistQueue::testInsertAfterCurrentAlreadyNext()
{
    m_queue.clear();
    QVector<Song> tracks;
    tracks.append(makeSong(1, "A"));  // 当前
    tracks.append(makeSong(2, "B"));  // 已在下一首位置
    tracks.append(makeSong(3, "C"));
    m_queue.setQueue(tracks, 0);  // 当前 = A

    // B 已在下一首位置(索引1) → 无操作
    bool moved = m_queue.insertAfterCurrent(makeSong(2, "B"));
    QVERIFY(!moved);
    QCOMPARE(m_queue.size(), 3);
    QCOMPARE(m_queue.tracks()[1].musicId, qint64(2));  // B 仍在索引1
}

void TestPlaylistQueue::testInsertAfterCurrentConsistency()
{
    m_queue.clear();
    QVector<Song> tracks;
    for (int i = 1; i <= 5; ++i) {
        tracks.append(makeSong(i, QString("歌%1").arg(i)));
    }
    m_queue.setQueue(tracks, 2);  // 当前 = 歌3(索引2)

    // 连续插入：新歌 + 已存在歌的移动
    m_queue.insertAfterCurrent(makeSong(6, "新歌"));   // 新增，不移动
    m_queue.insertAfterCurrent(makeSong(5, "歌5"));    // 已存在(原索引4)，移动
    m_queue.insertAfterCurrent(makeSong(1, "歌1"));    // 已存在(原索引0)，移动

    // 验证队列完整性
    QVERIFY(m_queue.size() > 0);
    QCOMPARE(m_queue.currentIndex(), 2);  // 当前曲索引不变

    // 验证无重复（去重生效）
    const QVector<Song>& result = m_queue.tracks();
    QSet<qint64> ids;
    for (const auto& s : result) {
        QVERIFY2(!ids.contains(s.musicId), "Duplicate musicId found in queue!");
        ids.insert(s.musicId);
    }
}

// ============================================================
// 播放模式
// ============================================================

void TestPlaylistQueue::testNextIndexSequential()
{
    QVector<Song> tracks;
    tracks.append(makeSong(1, "A"));
    tracks.append(makeSong(2, "B"));
    tracks.append(makeSong(3, "C"));
    m_queue.setQueue(tracks, 0);

    // 顺序播放（mode=0）：0→1→2→0（循环）
    QCOMPARE(m_queue.nextIndex(0), 1);
    m_queue.moveTo(1);
    QCOMPARE(m_queue.nextIndex(0), 2);
    m_queue.moveTo(2);
    QCOMPARE(m_queue.nextIndex(0), 0);  // 末尾回到开头
}

void TestPlaylistQueue::testNextIndexSingleLoop()
{
    QVector<Song> tracks;
    tracks.append(makeSong(1, "A"));
    tracks.append(makeSong(2, "B"));
    m_queue.setQueue(tracks, 0);

    // 单曲循环（mode=1）：nextIndex 返回下一首索引（由 PlayerController 决定是否停留）
    // 注：PlaylistQueue::nextIndex 的 mode=1 行为与 mode=0 相同（顺序）
    // 单曲循环逻辑在 PlayerController 层
    QCOMPARE(m_queue.nextIndex(1), 1);
}

void TestPlaylistQueue::testPrevIndexSequential()
{
    QVector<Song> tracks;
    tracks.append(makeSong(1, "A"));
    tracks.append(makeSong(2, "B"));
    tracks.append(makeSong(3, "C"));
    m_queue.setQueue(tracks, 2);

    // 顺序播放上一首：2→1→0→末尾
    QCOMPARE(m_queue.prevIndex(0), 1);
    m_queue.moveTo(1);
    QCOMPARE(m_queue.prevIndex(0), 0);
    m_queue.moveTo(0);
    QCOMPARE(m_queue.prevIndex(0), 2);  // 开头回到末尾
}

QTEST_MAIN(TestPlaylistQueue)
#include "tst_playlistqueue.moc"
