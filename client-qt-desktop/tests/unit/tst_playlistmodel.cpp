#include <QtTest/QtTest>
#include "ui/PlaylistModel.h"
#include <QJsonObject>
#include <QJsonArray>
#include <QSignalSpy>
#include <QModelIndex>

/**
 * @brief PlaylistModel 单元测试
 *
 * 覆盖范围（对齐 docs/12_testing.md Domain >70%）：
 *  - Phase 4 新增 removeByMusicId() 的 QAIM 契约正确性
 *  - setTracks / trackAt / tracks 一致性
 *  - rowCount 增减正确
 *  - beginRemoveRows/endRemoveRows 信号（rowsRemoved）仅在真正移除时触发
 *
 * 设计原则：
 *  - 纯模型测试，无网络/Service 依赖
 *  - musicId 在 JSON 中用字符串形式（与后端实际返回一致），验证 toVariant().toLongLong() 兼容性
 */
class TestPlaylistModel : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    // ===== setTracks / 基础查询 =====
    void testSetTracks();
    void testRowCount();
    void testTrackAtValid();
    void testTrackAtInvalid();

    // ===== Phase 4: removeByMusicId =====
    void testRemoveByMusicIdMiddle();
    void testRemoveByMusicIdFirst();
    void testRemoveByMusicIdLast();
    void testRemoveByMusicIdNotFound();
    void testRemoveByMusicIdEmptyModel();
    void testRemoveByMusicIdInvalidId();
    void testRemoveByMusicIdEmitsRowsRemoved();
    void testRemoveByMusicIdNotFoundNoSignal();
    void testRemoveByMusicIdNumericId();
    void testRemoveByMusicIdTracksConsistency();

private:
    PlaylistModel* m_model = nullptr;

    QJsonObject makeSong(qint64 musicId, const QString& name);
};

QJsonObject TestPlaylistModel::makeSong(qint64 musicId, const QString& name)
{
    QJsonObject song;
    // ★ musicId 用字符串形式（后端返回字符串），验证 toVariant().toLongLong() 兼容
    song["musicId"] = QString::number(musicId);
    song["name"] = name;
    song["artist"] = QString::fromUtf8("测试歌手");
    return song;
}

void TestPlaylistModel::initTestCase()
{
    m_model = new PlaylistModel(this);
    QVERIFY(m_model != nullptr);
}

void TestPlaylistModel::cleanupTestCase()
{
    delete m_model;
    m_model = nullptr;
}

void TestPlaylistModel::testSetTracks()
{
    QJsonArray tracks;
    tracks.append(makeSong(1001, "歌曲A"));
    tracks.append(makeSong(1002, "歌曲B"));
    tracks.append(makeSong(1003, "歌曲C"));

    m_model->setTracks(tracks);
    QCOMPARE(m_model->rowCount(), 3);
    QCOMPARE(m_model->tracks().size(), 3);
}

void TestPlaylistModel::testRowCount()
{
    m_model->setTracks(QJsonArray());
    QCOMPARE(m_model->rowCount(), 0);

    QJsonArray tracks;
    tracks.append(makeSong(1, "A"));
    m_model->setTracks(tracks);
    QCOMPARE(m_model->rowCount(), 1);
}

void TestPlaylistModel::testTrackAtValid()
{
    QJsonArray tracks;
    tracks.append(makeSong(2001, "第一首"));
    tracks.append(makeSong(2002, "第二首"));
    m_model->setTracks(tracks);

    QJsonObject song = m_model->trackAt(0);
    QCOMPARE(song["name"].toString(), QString::fromUtf8("第一首"));
    QCOMPARE(song["musicId"].toString(), QString("2001"));
}

void TestPlaylistModel::testTrackAtInvalid()
{
    m_model->setTracks(QJsonArray());
    QVERIFY(m_model->trackAt(0).isEmpty());
    QVERIFY(m_model->trackAt(-1).isEmpty());

    QJsonArray tracks;
    tracks.append(makeSong(1, "A"));
    m_model->setTracks(tracks);
    QVERIFY(m_model->trackAt(1).isEmpty());  // 越界
}

// ============================================================
// Phase 4: removeByMusicId 测试
// ============================================================

void TestPlaylistModel::testRemoveByMusicIdMiddle()
{
    QJsonArray tracks;
    tracks.append(makeSong(101, "A"));
    tracks.append(makeSong(102, "B"));
    tracks.append(makeSong(103, "C"));
    m_model->setTracks(tracks);

    bool removed = m_model->removeByMusicId(102);
    QVERIFY(removed);
    QCOMPARE(m_model->rowCount(), 2);
    QCOMPARE(m_model->trackAt(0)["musicId"].toString(), QString("101"));
    QCOMPARE(m_model->trackAt(1)["musicId"].toString(), QString("103"));
}

void TestPlaylistModel::testRemoveByMusicIdFirst()
{
    QJsonArray tracks;
    tracks.append(makeSong(201, "A"));
    tracks.append(makeSong(202, "B"));
    m_model->setTracks(tracks);

    bool removed = m_model->removeByMusicId(201);
    QVERIFY(removed);
    QCOMPARE(m_model->rowCount(), 1);
    QCOMPARE(m_model->trackAt(0)["musicId"].toString(), QString("202"));
}

void TestPlaylistModel::testRemoveByMusicIdLast()
{
    QJsonArray tracks;
    tracks.append(makeSong(301, "A"));
    tracks.append(makeSong(302, "B"));
    m_model->setTracks(tracks);

    bool removed = m_model->removeByMusicId(302);
    QVERIFY(removed);
    QCOMPARE(m_model->rowCount(), 1);
    QCOMPARE(m_model->trackAt(0)["musicId"].toString(), QString("301"));
}

void TestPlaylistModel::testRemoveByMusicIdNotFound()
{
    QJsonArray tracks;
    tracks.append(makeSong(401, "A"));
    m_model->setTracks(tracks);

    bool removed = m_model->removeByMusicId(999);
    QVERIFY(!removed);
    QCOMPARE(m_model->rowCount(), 1);
}

void TestPlaylistModel::testRemoveByMusicIdEmptyModel()
{
    m_model->setTracks(QJsonArray());

    bool removed = m_model->removeByMusicId(100);
    QVERIFY(!removed);
    QCOMPARE(m_model->rowCount(), 0);
}

void TestPlaylistModel::testRemoveByMusicIdInvalidId()
{
    QJsonArray tracks;
    tracks.append(makeSong(501, "A"));
    m_model->setTracks(tracks);

    // musicId <= 0 应直接返回 false，不触发 beginRemoveRows
    QVERIFY(!m_model->removeByMusicId(0));
    QVERIFY(!m_model->removeByMusicId(-1));
    QCOMPARE(m_model->rowCount(), 1);
}

void TestPlaylistModel::testRemoveByMusicIdEmitsRowsRemoved()
{
    QJsonArray tracks;
    tracks.append(makeSong(601, "A"));
    tracks.append(makeSong(602, "B"));
    m_model->setTracks(tracks);

    QSignalSpy spy(m_model, &QAbstractItemModel::rowsRemoved);
    QVERIFY(spy.isValid());

    bool removed = m_model->removeByMusicId(601);
    QVERIFY(removed);
    QCOMPARE(spy.count(), 1);

    // 验证信号参数：(parent, first, last)
    QList<QVariant> args = spy.takeFirst();
    QCOMPARE(args.at(1).toInt(), 0);  // first
    QCOMPARE(args.at(2).toInt(), 0);  // last
}

void TestPlaylistModel::testRemoveByMusicIdNotFoundNoSignal()
{
    QJsonArray tracks;
    tracks.append(makeSong(701, "A"));
    m_model->setTracks(tracks);

    QSignalSpy spy(m_model, &QAbstractItemModel::rowsRemoved);
    QVERIFY(spy.isValid());

    bool removed = m_model->removeByMusicId(999);
    QVERIFY(!removed);
    QCOMPARE(spy.count(), 0);  // 未找到不应触发 rowsRemoved
}

void TestPlaylistModel::testRemoveByMusicIdNumericId()
{
    // ★ 测试 musicId 为数值类型（而非字符串）时的兼容性
    QJsonArray tracks;
    QJsonObject song;
    song["musicId"] = 801;  // 数值类型
    song["name"] = "数值ID歌曲";
    tracks.append(song);
    m_model->setTracks(tracks);

    bool removed = m_model->removeByMusicId(801);
    QVERIFY(removed);
    QCOMPARE(m_model->rowCount(), 0);
}

void TestPlaylistModel::testRemoveByMusicIdTracksConsistency()
{
    QJsonArray tracks;
    tracks.append(makeSong(901, "A"));
    tracks.append(makeSong(902, "B"));
    tracks.append(makeSong(903, "C"));
    tracks.append(makeSong(904, "D"));
    m_model->setTracks(tracks);

    // 移除中间两首
    m_model->removeByMusicId(902);
    m_model->removeByMusicId(903);

    // 验证 tracks() 与 rowCount() 一致
    QJsonArray remaining = m_model->tracks();
    QCOMPARE(remaining.size(), 2);
    QCOMPARE(m_model->rowCount(), 2);
    QCOMPARE(remaining[0].toObject()["musicId"].toString(), QString("901"));
    QCOMPARE(remaining[1].toObject()["musicId"].toString(), QString("904"));
}

QTEST_MAIN(TestPlaylistModel)
#include "tst_playlistmodel.moc"
