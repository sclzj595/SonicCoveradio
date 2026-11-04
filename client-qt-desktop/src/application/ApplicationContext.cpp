#include "ApplicationContext.h"

#include "core/network/NetworkService.h"
#include "core/audio/AudioEngine.h"
#include "core/theme/ThemeManager.h"
#include "core/image/ImageLoader.h"
#include "core/network/HttpClient.h"
#include "core/utils/MemoryMonitor.h"
#include "core/cache/LyricCache.h"
#include "domain/PlaybackEventBus.h"
#include "application/PlayerController.h"
#include "service/download/DownloadManager.h"
#include "service/offline/LocalCache.h"
#include "service/offline/LocalSearch.h"
#include "service/offline/OfflineModeManager.h"
#include "service/config/ConfigService.h"
#include "service/analytics/PlaybackStatsService.h"
#include "service/sync/SyncClient.h"
#include "service/local/LocalMusicScanner.h"
#include "service/updater/AutoUpdater.h"
#include "service/search/SearchService.h"
#include "service/playlist/PlaylistService.h"
#include "service/like/LikeService.h"
#include "utils/Logger.hpp"

#include <QThread>

ApplicationContext::ApplicationContext(QObject* parent)
    : QObject(parent)
{
}

ApplicationContext::~ApplicationContext()
{
    shutdown();
}

DownloadManager* ApplicationContext::downloadManager() const
{
    return m_downloadManager.get();
}

LocalCache* ApplicationContext::localCache() const
{
    return m_localCache.get();
}

ConfigService* ApplicationContext::configService() const
{
    return m_configService.get();
}

PlaybackStatsService* ApplicationContext::playbackStatsService() const
{
    return m_playbackStatsService.get();
}

SyncClient* ApplicationContext::syncClient() const
{
    return m_syncClient.get();
}

LocalMusicScanner* ApplicationContext::localMusicScanner() const
{
    return m_localMusicScanner.get();
}

AutoUpdater* ApplicationContext::autoUpdater() const
{
    return m_autoUpdater.get();
}

LocalSearch* ApplicationContext::localSearch() const
{
    return m_localSearch.get();
}

OfflineModeManager* ApplicationContext::offlineModeManager() const
{
    return m_offlineModeManager.get();
}

MemoryMonitor* ApplicationContext::memoryMonitor() const
{
    return m_memoryMonitor.get();
}

PlaybackEventBus* ApplicationContext::eventBus() const
{
    return m_eventBus.get();
}

SearchService* ApplicationContext::searchService() const
{
    return m_searchService.get();
}

PlaylistService* ApplicationContext::playlistService() const
{
    return m_playlistService.get();
}

LikeService* ApplicationContext::likeService() const
{
    return m_likeService.get();
}

LyricCache* ApplicationContext::lyricCache() const
{
    return m_lyricCache.get();
}

void ApplicationContext::initialize()
{
    LOG_INFO("[ApplicationContext]" << "initializing core components");

    m_configService = std::make_unique<ConfigService>();

    m_networkService = std::make_unique<NetworkService>(m_configService.get(), nullptr);
    m_networkService->start();

    m_audioEngine = std::make_unique<AudioEngine>(this);

    m_themeManager = std::make_unique<ThemeManager>(this);

    m_imageLoader = std::make_unique<ImageLoader>(m_networkService.get(), this);

    m_memoryMonitor = std::make_unique<MemoryMonitor>(m_imageLoader.get(), this);

    m_httpClient = std::make_unique<HttpClient>(this);

    m_eventBus = std::make_unique<PlaybackEventBus>(this);

    m_localCache = std::make_unique<LocalCache>(this);

    m_downloadManager = std::make_unique<DownloadManager>(this);

    m_playbackStatsService = std::make_unique<PlaybackStatsService>(this);

    m_syncClient = std::make_unique<SyncClient>(this);

    m_localMusicScanner = std::make_unique<LocalMusicScanner>(this);

    m_localSearch = std::make_unique<LocalSearch>(m_localCache.get(), this);

    m_offlineModeManager = std::make_unique<OfflineModeManager>(this);

    m_autoUpdater = std::make_unique<AutoUpdater>("", "", this);

    m_searchService = std::make_unique<SearchService>(
        m_networkService.get(),
        m_localSearch.get(),
        m_localCache.get(),
        this
    );

    m_playlistService = std::make_unique<PlaylistService>(
        m_networkService.get(),
        this
    );

    m_likeService = std::make_unique<LikeService>(
        m_networkService.get(),
        this
    );

    m_lyricCache = std::make_unique<LyricCache>(this);

    m_playerController = std::make_unique<PlayerController>(
        m_networkService.get(),
        m_audioEngine.get(),
        m_localCache.get(),
        m_offlineModeManager.get(),
        m_playbackStatsService.get(),
        m_eventBus.get(),
        m_lyricCache.get(),
        this
    );

    m_downloadManager->start();

    LOG_INFO("[ApplicationContext]" << "core components initialized, thread=" << QThread::currentThreadId());
}

void ApplicationContext::shutdown()
{
    LOG_INFO("[ApplicationContext]" << "shutting down core components");

    m_playerController.reset();
    m_audioEngine.reset();

    if (m_networkService) {
        m_networkService->shutdown();
        m_networkService.reset();
    }

    if (m_httpClient) {
        m_httpClient->shutdown();
        m_httpClient.reset();
    }

    m_downloadManager.reset();
    m_playbackStatsService.reset();
    m_syncClient.reset();
    m_localMusicScanner.reset();
    m_localSearch.reset();
    m_offlineModeManager.reset();
    m_autoUpdater.reset();
    m_localCache.reset();
    m_configService.reset();
    m_imageLoader.reset();
    m_memoryMonitor.reset();
    m_eventBus.reset();
    m_themeManager.reset();
    m_likeService.reset();
    m_playlistService.reset();

    m_components.clear();

    LOG_INFO("[ApplicationContext]" << "core components shutdown complete");
}
