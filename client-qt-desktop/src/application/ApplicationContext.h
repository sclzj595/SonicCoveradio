#pragma once

#include <QObject>
#include <memory>
#include <utility>

class NetworkService;
class AudioEngine;
class PlayerController;
class ThemeManager;
class ImageLoader;
class HttpClient;
class DownloadManager;
class LocalCache;
class ConfigService;
class PlaybackStatsService;
class SyncClient;
class LocalMusicScanner;
class AutoUpdater;
class LocalSearch;
class OfflineModeManager;
class MemoryMonitor;
class PlaybackEventBus;
class SearchService;
class PlaylistService;
class LikeService;
class LyricCache;

template<typename T>
struct Component {
    std::unique_ptr<T> instance;
    bool owns = true;
};

class ApplicationContext : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ApplicationContext)

public:
    explicit ApplicationContext(QObject* parent = nullptr);
    ~ApplicationContext() override;

    void initialize();
    void shutdown();

    NetworkService* networkService() const { return m_networkService.get(); }
    AudioEngine* audioEngine() const { return m_audioEngine.get(); }
    PlayerController* playerController() const { return m_playerController.get(); }
    ThemeManager* themeManager() const { return m_themeManager.get(); }
    ImageLoader* imageLoader() const { return m_imageLoader.get(); }
    HttpClient* httpClient() const { return m_httpClient.get(); }

    DownloadManager* downloadManager() const;
    LocalCache* localCache() const;
    ConfigService* configService() const;
    PlaybackStatsService* playbackStatsService() const;
    SyncClient* syncClient() const;
    LocalMusicScanner* localMusicScanner() const;
    AutoUpdater* autoUpdater() const;
    LocalSearch* localSearch() const;
    OfflineModeManager* offlineModeManager() const;
    MemoryMonitor* memoryMonitor() const;
    PlaybackEventBus* eventBus() const;
    SearchService* searchService() const;
    PlaylistService* playlistService() const;
    LikeService* likeService() const;
    LyricCache* lyricCache() const;

    template<typename T, typename... Args>
    T* registerComponent(Args&&... args) {
        static_assert(std::is_base_of<QObject, T>::value, "Component must be QObject");
        auto ptr = new T(std::forward<Args>(args)...);
        m_components.push_back(std::unique_ptr<QObject>(ptr));
        return ptr;
    }

    template<typename T>
    T* getComponent() const {
        for (const auto& comp : m_components) {
            if (auto* ptr = qobject_cast<T*>(comp.get())) {
                return ptr;
            }
        }
        return nullptr;
    }

private:
    std::unique_ptr<NetworkService> m_networkService;
    std::unique_ptr<AudioEngine> m_audioEngine;
    std::unique_ptr<PlayerController> m_playerController;
    std::unique_ptr<ThemeManager> m_themeManager;
    std::unique_ptr<ImageLoader> m_imageLoader;
    std::unique_ptr<HttpClient> m_httpClient;

    std::unique_ptr<DownloadManager> m_downloadManager;
    std::unique_ptr<LocalCache> m_localCache;
    std::unique_ptr<ConfigService> m_configService;
    std::unique_ptr<PlaybackStatsService> m_playbackStatsService;
    std::unique_ptr<SyncClient> m_syncClient;
    std::unique_ptr<LocalMusicScanner> m_localMusicScanner;
    std::unique_ptr<AutoUpdater> m_autoUpdater;
    std::unique_ptr<LocalSearch> m_localSearch;
    std::unique_ptr<OfflineModeManager> m_offlineModeManager;
    std::unique_ptr<MemoryMonitor> m_memoryMonitor;
    std::unique_ptr<PlaybackEventBus> m_eventBus;
    std::unique_ptr<SearchService> m_searchService;
    std::unique_ptr<PlaylistService> m_playlistService;
    std::unique_ptr<LikeService> m_likeService;
    std::unique_ptr<LyricCache> m_lyricCache;

    std::vector<std::unique_ptr<QObject>> m_components;
};
