#include <QtTest/QtTest>
#include "domain/RetryPolicy.h"

class TestRetryPolicy : public QObject
{
    Q_OBJECT

private slots:
    void testDelayForAttempt();
    void testQualityForAttempt();
    void testStandardQualityDegradation();
    void testQuickFallback();
    void testNoDegradation();
    void testIsValid();
};

void TestRetryPolicy::testDelayForAttempt()
{
    RetryPolicy p;
    p.baseDelayMs = 100;
    p.backoffMultiplier = 2.0f;
    p.maxDelayMs = 1000;

    QCOMPARE(p.delayForAttempt(0), 0);
    QCOMPARE(p.delayForAttempt(1), 0);
    QCOMPARE(p.delayForAttempt(2), 100);
    QCOMPARE(p.delayForAttempt(3), 200);
    QCOMPARE(p.delayForAttempt(4), 400);
    QCOMPARE(p.delayForAttempt(5), 800);
    QCOMPARE(p.delayForAttempt(6), 1000);
}

void TestRetryPolicy::testQualityForAttempt()
{
    RetryPolicy p;
    p.qualityChain = {AudioQuality::Lossless, AudioQuality::ExHigh, AudioQuality::Standard};

    QCOMPARE(p.qualityForAttempt(0), AudioQuality::Lossless);
    QCOMPARE(p.qualityForAttempt(1), AudioQuality::ExHigh);
    QCOMPARE(p.qualityForAttempt(2), AudioQuality::Standard);
    QCOMPARE(p.qualityForAttempt(3), AudioQuality::Standard);
    QCOMPARE(p.qualityForAttempt(-1), AudioQuality::Standard);
}

void TestRetryPolicy::testStandardQualityDegradation()
{
    auto p = RetryPolicies::standardQualityDegradation();
    QCOMPARE(p.maxRetries, 5);
    QCOMPARE(p.baseDelayMs, 300);
    QCOMPARE(p.backoffMultiplier, 1.3f);
    QCOMPARE(p.maxDelayMs, 3000);
    QVERIFY(!p.qualityChain.isEmpty());
}

void TestRetryPolicy::testQuickFallback()
{
    auto p = RetryPolicies::quickFallback();
    QCOMPARE(p.maxRetries, 2);
    QCOMPARE(p.baseDelayMs, 100);
    QCOMPARE(p.backoffMultiplier, 1.0f);
    QCOMPARE(p.qualityChain.size(), 2);
}

void TestRetryPolicy::testNoDegradation()
{
    auto p = RetryPolicies::noDegradation();
    QCOMPARE(p.maxRetries, 1);
    QCOMPARE(p.baseDelayMs, 0);
    QCOMPARE(p.qualityChain.size(), 1);
}

void TestRetryPolicy::testIsValid()
{
    RetryPolicy p;
    QVERIFY(p.isValid());

    p.maxRetries = 0;
    QVERIFY(!p.isValid());

    p.maxRetries = 5;
    p.qualityChain.clear();
    QVERIFY(!p.isValid());
}

QTEST_MAIN(TestRetryPolicy)
#include "tst_retrypolicy.moc"
