#include <QtTest/QtTest>
#include "domain/PlaybackSession.h"

/**
 * @brief PlaybackSession 单元测试
 *
 * 覆盖范围：
 *  - 状态转换：Created → Fetching → Preparing → Playing → Finished
 *  - 异常终止：Cancelled / Timeout / Error
 *  - 终态判断：isTerminal() / isActive()
 *  - 存活时间计算：elapsedMs()
 */
class TestPlaybackSession : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void testInitialState();
    void testStateTransitions();
    void testTerminalStates();
    void testActiveStates();
    void testElapsedMs();
    void testErrorState();
    void testTimeoutState();

private:
    PlaybackSession m_session;
};

void TestPlaybackSession::initTestCase()
{
    QCOMPARE(m_session.state, PlaybackSessionState::Created);
    QCOMPARE(m_session.sessionId, quint64(0));
    QCOMPARE(m_session.retryCount, 0);
}

void TestPlaybackSession::cleanupTestCase()
{
}

void TestPlaybackSession::testInitialState()
{
    PlaybackSession session;
    QVERIFY(!session.createdAt.isValid());
    QVERIFY(!session.finishedAt.isValid());
    QVERIFY(!session.lastError.has_value());
    QVERIFY(!session.resolvedUrl.has_value());
    QCOMPARE(session.retryCount, 0);
}

void TestPlaybackSession::testStateTransitions()
{
    PlaybackSession session;
    session.sessionId = 123;
    session.createdAt = QDateTime::currentDateTimeUtc();

    session.markFetching();
    QCOMPARE(session.state, PlaybackSessionState::Fetching);

    PlaybackUrl url;
    url.url = QStringLiteral("http://test.com/audio.mp3");
    url.quality = AudioQuality::ExHigh;
    session.markPreparing(url);
    QCOMPARE(session.state, PlaybackSessionState::Preparing);
    QVERIFY(session.resolvedUrl.has_value());
    QCOMPARE(session.resolvedUrl->url, QStringLiteral("http://test.com/audio.mp3"));

    session.markPlaying();
    QCOMPARE(session.state, PlaybackSessionState::Playing);

    session.markPaused();
    QCOMPARE(session.state, PlaybackSessionState::Paused);

    session.markPlaying();
    QCOMPARE(session.state, PlaybackSessionState::Playing);

    session.markFinished();
    QCOMPARE(session.state, PlaybackSessionState::Finished);
    QVERIFY(session.finishedAt.isValid());
}

void TestPlaybackSession::testTerminalStates()
{
    PlaybackSession session;

    session.markFinished();
    QVERIFY(session.isTerminal());
    QVERIFY(!session.isActive());

    PlaybackSession session2;
    session2.markCancelled();
    QVERIFY(session2.isTerminal());

    PlaybackSession session3;
    session3.markTimeout();
    QVERIFY(session3.isTerminal());

    PlaybackSession session4;
    PlaybackError error;
    error.code = PlaybackErrorCode::SourceUnavailable;
    session4.markError(error);
    QVERIFY(session4.isTerminal());
}

void TestPlaybackSession::testActiveStates()
{
    PlaybackSession session;
    QVERIFY(session.isActive());

    session.markFetching();
    QVERIFY(session.isActive());

    PlaybackUrl url;
    session.markPreparing(url);
    QVERIFY(session.isActive());

    session.markPlaying();
    QVERIFY(session.isActive());

    session.markPaused();
    QVERIFY(session.isActive());

    session.markFinished();
    QVERIFY(!session.isActive());
}

void TestPlaybackSession::testElapsedMs()
{
    PlaybackSession session;
    QCOMPARE(session.elapsedMs(), qint64(0));

    session.createdAt = QDateTime::currentDateTimeUtc();
    qint64 elapsedBefore = session.elapsedMs();
    QTest::qSleep(10);
    qint64 elapsedAfter = session.elapsedMs();
    QVERIFY(elapsedAfter >= elapsedBefore);

    session.finishedAt = QDateTime::currentDateTimeUtc();
    qint64 finishedElapsed = session.elapsedMs();
    QTest::qSleep(10);
    QCOMPARE(session.elapsedMs(), finishedElapsed);
}

void TestPlaybackSession::testErrorState()
{
    PlaybackSession session;
    PlaybackError error;
    error.code = PlaybackErrorCode::NetworkError;
    error.description = QStringLiteral("Network timeout");

    session.markError(error);
    QCOMPARE(session.state, PlaybackSessionState::Error);
    QVERIFY(session.lastError.has_value());
    QCOMPARE(session.lastError->code, PlaybackErrorCode::NetworkError);
    QCOMPARE(session.lastError->description, QStringLiteral("Network timeout"));
}

void TestPlaybackSession::testTimeoutState()
{
    PlaybackSession session;
    session.createdAt = QDateTime::currentDateTimeUtc();

    session.markTimeout();
    QCOMPARE(session.state, PlaybackSessionState::Timeout);
    QVERIFY(session.finishedAt.isValid());
    QVERIFY(session.isTerminal());
}

QTEST_MAIN(TestPlaybackSession)
#include "tst_playbacksession.moc"
