#include "NavigationManager.h"
#include "MainWindow.h"
#include "login/LoginWidget.h"
#include "HomeWidget.h"
#include "SearchWidget.h"
#include "PlaylistWidget.h"
#include "PlaylistDetailWidget.h"
#include "HistoryWidget.h"
#include "LikesWidget.h"
#include "LocalMusicWidget.h"
#include "SettingsWidget.h"
#include "ImmersivePlayerWidget.h"
#include "playbar/PlayerBar.h"
#include "application/PlayerController.h"
#include "core/theme/ThemeManager.h"
#include "utils/Logger.hpp"

NavigationManager::NavigationManager(MainWindow* mainWindow, QStackedWidget* stack,
                                       ThemeManager* themeManager, QObject* parent)
    : QObject(parent)
    , m_mainWindow(mainWindow)
    , m_stack(stack)
    , m_themeManager(themeManager)
{
}

void NavigationManager::initialize(
    LoginWidget* loginWidget,
    HomeWidget* homeWidget,
    SearchWidget* searchWidget,
    PlaylistWidget* playlistWidget,
    PlaylistDetailWidget* playlistDetailWidget,
    HistoryWidget* historyWidget,
    LikesWidget* likesWidget,
    LocalMusicWidget* localMusicWidget,
    SettingsWidget* settingsWidget,
    ImmersivePlayerWidget* immersiveWidget,
    PlayerBar* playerBar)
{
    m_loginWidget = loginWidget;
    m_homeWidget = homeWidget;
    m_searchWidget = searchWidget;
    m_playlistWidget = playlistWidget;
    m_playlistDetailWidget = playlistDetailWidget;
    m_historyWidget = historyWidget;
    m_likesWidget = likesWidget;
    m_localMusicWidget = localMusicWidget;
    m_settingsWidget = settingsWidget;
    m_immersiveWidget = immersiveWidget;
    m_playerBar = playerBar;

    setupNavigationBindings();
    setupPlaybackBindings();

    LOG_INFO("[NavigationManager]" << "initialized with " << m_connections.size() << " signal connections");
}

void NavigationManager::setupNavigationBindings()
{
    m_connections.push_back(connect(m_loginWidget, &LoginWidget::loginSuccess,
        m_mainWindow, [this]() {
            m_mainWindow->showEnteringOverlay();
        }));

    m_connections.push_back(connect(m_playlistWidget, &PlaylistWidget::playlistClicked,
        m_mainWindow, [this](qint64 playlistId) {
            m_mainWindow->showPlaylistDetail(playlistId);
        }));

    m_connections.push_back(connect(m_playlistDetailWidget, &PlaylistDetailWidget::backRequested,
        m_mainWindow, [this]() {
            switchPage(Page::Playlists);
        }));

    m_connections.push_back(connect(m_settingsWidget, &SettingsWidget::themeToggleRequested,
        m_mainWindow, &MainWindow::toggleTheme));

    m_connections.push_back(connect(m_homeWidget, &HomeWidget::playlistClicked,
        m_mainWindow, [this](qint64 playlistId) {
            m_mainWindow->showPlaylistDetail(playlistId);
        }));

    m_connections.push_back(connect(m_homeWidget, &HomeWidget::navigateTo,
        m_mainWindow, [this](int pageIdx) {
            if (pageIdx < 0 || pageIdx > static_cast<int>(Page::Immersive)) {
                return;
            }
            Page page = static_cast<Page>(pageIdx);
            switchPage(page);

            switch (page) {
            case Page::Playlists:
                m_playlistWidget->loadPlaylists();
                break;
            case Page::Likes:
                m_likesWidget->loadLikes();
                break;
            case Page::History:
                m_historyWidget->loadHistory();
                break;
            case Page::LocalMusic:
                m_localMusicWidget->refresh();
                break;
            default:
                break;
            }
        }));

    m_connections.push_back(connect(m_homeWidget, &HomeWidget::searchRequested,
        m_mainWindow, [this](const QString& kw) {
            switchPage(Page::Search);
            m_searchWidget->search(kw);
        }));

    m_connections.push_back(connect(m_themeManager, &ThemeManager::themeChanged,
        m_mainWindow, &MainWindow::onThemeChanged, Qt::QueuedConnection));
}

void NavigationManager::setupPlaybackBindings()
{
    m_connections.push_back(connect(m_searchWidget, &SearchWidget::playRequested,
        m_playerBar, &PlayerBar::playSong));

    m_connections.push_back(connect(m_searchWidget, &SearchWidget::playPlaylistRequested,
        m_playerBar, &PlayerBar::playPlaylist));

    m_connections.push_back(connect(m_playlistWidget, &PlaylistWidget::playRequested,
        m_playerBar, &PlayerBar::playSong));

    m_connections.push_back(connect(m_playlistDetailWidget, &PlaylistDetailWidget::playRequested,
        m_playerBar, &PlayerBar::playSong));

    m_connections.push_back(connect(m_playlistDetailWidget, &PlaylistDetailWidget::playPlaylistRequested,
        m_playerBar, &PlayerBar::playPlaylist));

    m_connections.push_back(connect(m_historyWidget, &HistoryWidget::playRequested,
        m_playerBar, &PlayerBar::playSong));

    m_connections.push_back(connect(m_likesWidget, &LikesWidget::playRequested,
        m_playerBar, &PlayerBar::playSong));

    m_connections.push_back(connect(m_localMusicWidget, &LocalMusicWidget::playRequested,
        m_playerBar, &PlayerBar::playSong));

    m_connections.push_back(connect(m_homeWidget, &HomeWidget::playRequested,
        m_playerBar, &PlayerBar::playSong));

    m_connections.push_back(connect(m_homeWidget, &HomeWidget::playPlaylistRequested,
        m_playerBar, &PlayerBar::playPlaylist));
}

void NavigationManager::switchPage(Page page)
{
    m_stack->setCurrentIndex(static_cast<int>(page));
    updateNavActive(page);
}

void NavigationManager::updateNavActive(Page page)
{
    m_mainWindow->updateNavActive(static_cast<MainWindow::Page>(page));
}

void NavigationManager::updateNavVisibility(bool loggedIn)
{
    m_mainWindow->updateNavVisibility(loggedIn);
}
