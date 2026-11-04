#pragma once

#include <QObject>
#include <QStackedWidget>
#include <QVector>
#include <QMetaObject>

class MainWindow;
class LoginWidget;
class HomeWidget;
class SearchWidget;
class PlaylistWidget;
class PlaylistDetailWidget;
class HistoryWidget;
class LikesWidget;
class LocalMusicWidget;
class SettingsWidget;
class ImmersivePlayerWidget;
class PlayerBar;
class ThemeManager;

class NavigationManager : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(NavigationManager)

public:
    enum class Page { Login, Home, Search, Playlists, PlaylistDetail, History, Likes, LocalMusic, Settings, Immersive };

    explicit NavigationManager(MainWindow* mainWindow, QStackedWidget* stack,
                               ThemeManager* themeManager, QObject* parent = nullptr);

    void initialize(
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
        PlayerBar* playerBar
    );

    void switchPage(Page page);
    void updateNavActive(Page page);
    void updateNavVisibility(bool loggedIn);

private:
    void setupNavigationBindings();
    void setupPlaybackBindings();

    MainWindow* m_mainWindow = nullptr;
    QStackedWidget* m_stack = nullptr;
    ThemeManager* m_themeManager = nullptr;

    LoginWidget* m_loginWidget = nullptr;
    HomeWidget* m_homeWidget = nullptr;
    SearchWidget* m_searchWidget = nullptr;
    PlaylistWidget* m_playlistWidget = nullptr;
    PlaylistDetailWidget* m_playlistDetailWidget = nullptr;
    HistoryWidget* m_historyWidget = nullptr;
    LikesWidget* m_likesWidget = nullptr;
    LocalMusicWidget* m_localMusicWidget = nullptr;
    SettingsWidget* m_settingsWidget = nullptr;
    ImmersivePlayerWidget* m_immersiveWidget = nullptr;
    PlayerBar* m_playerBar = nullptr;

    QVector<QMetaObject::Connection> m_connections;
};
