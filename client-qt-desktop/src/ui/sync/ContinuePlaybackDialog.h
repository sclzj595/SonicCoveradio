#pragma once

#include <QDialog>
#include <QJsonObject>

class QLabel;
class QPushButton;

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

    QJsonObject m_state;
    QLabel* m_titleLabel = nullptr;
    QLabel* m_artistLabel = nullptr;
    QLabel* m_deviceLabel = nullptr;
    QLabel* m_positionLabel = nullptr;
    QPushButton* m_continueBtn = nullptr;
    QPushButton* m_skipBtn = nullptr;
};
