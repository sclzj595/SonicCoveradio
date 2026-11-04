#pragma once

#include <QWidget>
#include <QLabel>
#include <QTimer>
#include <QPropertyAnimation>
#include <QQueue>

class ThemeManager;

class SCToastWidget : public QWidget
{
    Q_OBJECT

public:
    enum class Type { Info, Success, Warning, Error };

    static SCToastWidget& instance();
    static void setThemeManager(ThemeManager* tm) { s_themeManager = tm; }

    void showMessage(const QString& text, Type type = Type::Info, int ms = 2500);

    static void info(const QString& text, int ms = 2500);
    static void success(const QString& text, int ms = 2500);
    static void warning(const QString& text, int ms = 2500);
    static void error(const QString& text, int ms = 2500);

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    explicit SCToastWidget(QWidget* parent = nullptr);
    ~SCToastWidget() override;
    SCToastWidget(const SCToastWidget&) = delete;
    SCToastWidget& operator=(const SCToastWidget&) = delete;

    void processQueue();
    void startHideTimer();

    QString typeIcon(Type t) const;

    struct QueuedToast {
        QString text;
        Type type;
        int ms;
    };

    QLabel* m_icon = nullptr;
    QLabel* m_text = nullptr;
    QTimer* m_hideTimer = nullptr;
    QPropertyAnimation* m_anim = nullptr;

    QQueue<QueuedToast> m_queue;
    bool m_showing = false;

    static ThemeManager* s_themeManager;
};
