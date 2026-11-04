#include "TrayManager.h"
#include "MainWindow.h"
#include "core/theme/ThemeManager.h"
#include <QApplication>
#include <QStyle>
#include <QIcon>

TrayManager::TrayManager(MainWindow* mainWindow, ThemeManager* themeManager, QObject* parent)
    : QObject(parent)
    , m_mainWindow(mainWindow)
    , m_themeManager(themeManager)
    , m_tray(new QSystemTrayIcon(this))
    , m_menu(new QMenu)
{
    m_tray->setIcon(QIcon(m_themeManager->appIconPath()));
    m_tray->setToolTip("SonicCoveradio");

    setupMenu();
    m_tray->setContextMenu(m_menu);

    connect(m_tray, &QSystemTrayIcon::activated, this, &TrayManager::onTrayActivated);
    connect(m_themeManager, &ThemeManager::themeChanged, this, [this]() {
        m_tray->setIcon(QIcon(m_themeManager->appIconPath()));
    });

    m_tray->show();
}

TrayManager::~TrayManager()
{
    // ★ P1修复: m_tray 的 parent 是 this (QObject 父子树自动管理)，
    //   无需手动 delete，避免 double-delete
    delete m_menu;  // m_menu 无 parent，需手动释放
}

void TrayManager::setupMenu()
{
    QAction* showAct = m_menu->addAction("显示主窗口");
    connect(showAct, &QAction::triggered, m_mainWindow, [this]() {
        m_mainWindow->showNormal();
        m_mainWindow->activateWindow();
    });

    m_menu->addSeparator();

    m_playPauseAction = m_menu->addAction("播放/暂停");
    connect(m_playPauseAction, &QAction::triggered, this, &TrayManager::playPauseToggled);

    QAction* nextAct = m_menu->addAction("下一首");
    connect(nextAct, &QAction::triggered, this, &TrayManager::nextTrack);

    QAction* prevAct = m_menu->addAction("上一首");
    connect(prevAct, &QAction::triggered, this, &TrayManager::prevTrack);

    m_menu->addSeparator();

    QAction* quitAct = m_menu->addAction("退出");
    connect(quitAct, &QAction::triggered, this, &TrayManager::quitRequested);
}

void TrayManager::showMessage(const QString& title, const QString& msg)
{
    m_tray->showMessage(title, msg, QSystemTrayIcon::Information, 3000);
}

void TrayManager::onTrayActivated(QSystemTrayIcon::ActivationReason reason)
{
    if (reason == QSystemTrayIcon::DoubleClick || reason == QSystemTrayIcon::Trigger) {
        m_mainWindow->showNormal();
        m_mainWindow->activateWindow();
    }
}
