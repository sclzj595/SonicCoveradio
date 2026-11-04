$content = @"
#include "ui/sync/ContinuePlaybackDialog.h"
#include "utils/Logger.hpp"

#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>

ContinuePlaybackDialog::ContinuePlaybackDialog(const QJsonObject& state, QWidget* parent)
    : QDialog(parent)
    , m_state(state)
{
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setModal(true);
    setupUI();
}

ContinuePlaybackDialog::~ContinuePlaybackDialog() {}

void ContinuePlaybackDialog::setupUI()
{
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(12);
    mainLayout->setContentsMargins(24, 24, 24, 24);

    QLabel* iconLabel = new QLabel(this);
    iconLabel->setText(QStringLiteral("🎵"));
    iconLabel->setAlignment(Qt::AlignCenter);
    iconLabel->setStyleSheet("font-size: 48px;");
    mainLayout->addWidget(iconLabel);

    QLabel* titleLabel = new QLabel(tr("继续播放"), this);
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setStyleSheet("font-size: 18px; font-weight: bold; color: #ffffff;");
    mainLayout->addWidget(titleLabel);

    QString musicName = m_state.value("name").toString(tr("未知歌曲"));
    QString artist = m_state.value("artist").toString(tr("未知歌手"));

    m_titleLabel = new QLabel(musicName, this);
    m_titleLabel->setAlignment(Qt::AlignCenter);
    m_titleLabel->setStyleSheet("font-size: 14px; color: #ffffff;");
    m_titleLabel->setWordWrap(true);
    mainLayout->addWidget(m_titleLabel);

    m_artistLabel = new QLabel(artist, this);
    m_artistLabel->setAlignment(Qt::AlignCenter);
    m_artistLabel->setStyleSheet("font-size: 12px; color: rgba(255,255,255,0.7);");
    mainLayout->addWidget(m_artistLabel);

    QString deviceName = m_state.value("activeDeviceName").toString(tr("其他设备"));
    m_deviceLabel = new QLabel(tr("来自: %1").arg(deviceName), this);
    m_deviceLabel->setAlignment(Qt::AlignCenter);
    m_deviceLabel->setStyleSheet("font-size: 11px; color: rgba(255,255,255,0.5);");
    mainLayout->addWidget(m_deviceLabel);

    qint64 posMs = m_state.value("positionMs").toInt(0);
    qint64 durMs = m_state.value("durationMs").toInt(0);
    QString posStr = QString("%1:%2").arg(posMs / 60000).arg((posMs % 60000) / 1000, 2, 10, QChar("0"));
    QString durStr = QString("%1:%2").arg(durMs / 60000).arg((durMs % 60000) / 1000, 2, 10, QChar("0"));

    m_positionLabel = new QLabel(QString("%1 / %2").arg(posStr).arg(durStr), this);
    m_positionLabel->setAlignment(Qt::AlignCenter);
    m_positionLabel->setStyleSheet("font-size: 11px; color: rgba(255,255,255,0.5);");
    mainLayout->addWidget(m_positionLabel);

    QHBoxLayout* btnLayout = new QHBoxLayout();
    btnLayout->setSpacing(12);

    m_skipBtn = new QPushButton(tr("跳过"), this);
    m_skipBtn->setStyleSheet(
        "QPushButton { font-size: 13px; padding: 8px 24px; "
        "border-radius: 20px; border: 1px solid rgba(255,255,255,0.3); "
        "color: #ffffff; background: rgba(255,255,255,0.1); } "
        "QPushButton:hover { background: rgba(255,255,255,0.2); }"
    );
    btnLayout->addWidget(m_skipBtn);

    m_continueBtn = new QPushButton(tr("继续播放"), this);
    m_continueBtn->setStyleSheet(
        "QPushButton { font-size: 13px; padding: 8px 24px; "
        "border-radius: 20px; border: none; "
        "color: #1a1a1a; background: #4ade80; } "
        "QPushButton:hover { background: #22c55e; }"
    );
    btnLayout->addWidget(m_continueBtn);

    mainLayout->addLayout(btnLayout);

    connect(m_continueBtn, &QPushButton::clicked, this, [this]() {
        emit continueRequested();
        close();
    });

    connect(m_skipBtn, &QPushButton::clicked, this, [this]() {
        emit skipRequested();
        close();
    });

    setStyleSheet(
        "ContinuePlaybackDialog { "
        "background: rgba(30, 30, 30, 0.95); "
        "border-radius: 16px; "
        "backdrop-filter: blur(20px); "
        "}"
    );

    resize(280, 260);
}
"@
Set-Content -Path "g:\GitLocal\lzjGlobalVideo\client-qt-desktop\src\ui\sync\ContinuePlaybackDialog.cpp" -Value $content -Encoding UTF8
