$content = @"
#pragma once

#include <QDialog>
#include <QJsonObject>

class QLabel;
class QPushButton;
class QVBoxLayout;
class QHBoxLayout;

class ContinuePlaybackDialog : public QDialog
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ContinuePlaybackDialog)

public:
    explicit ContinuePlaybackDialog(const QJsonObject& state, QWidget* parent = nullptr);
    ~ContinuePlaybackDialog() override;

signals:
    void continueRequested();
    void skipRequested();

private:
    void setupUI();
    void updateState(const QJsonObject& state);

    QJsonObject m_state;
    QLabel* m_titleLabel = nullptr;
    QLabel* m_artistLabel = nullptr;
    QLabel* m_deviceLabel = nullptr;
    QLabel* m_positionLabel = nullptr;
    QPushButton* m_continueBtn = nullptr;
    QPushButton* m_skipBtn = nullptr;
};
"@
Set-Content -Path "g:\GitLocal\lzjGlobalVideo\client-qt-desktop\src\ui\sync\ContinuePlaybackDialog.h" -Value $content -Encoding UTF8
