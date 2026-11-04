#pragma once

#include <QObject>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QAction>

class MainWindow;
class ThemeManager;

/**
 * 系统托盘管理器：最小化到托盘、右键菜单、双击恢复
 */
class TrayManager : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(TrayManager)

public:
    explicit TrayManager(MainWindow* mainWindow, ThemeManager* themeManager, QObject* parent = nullptr);
    ~TrayManager();

    void show();
    void showMessage(const QString& title, const QString& msg);

signals:
    void playPauseToggled();
    void nextTrack();
    void prevTrack();
    void quitRequested();

private:
    void setupMenu();
    void onTrayActivated(QSystemTrayIcon::ActivationReason reason);

    MainWindow* m_mainWindow;
    ThemeManager* m_themeManager;
    QSystemTrayIcon* m_tray;
    QMenu* m_menu;
    QAction* m_playPauseAction;
};
