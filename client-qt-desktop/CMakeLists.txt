cmake_minimum_required(VERSION 3.24)
project(SonicCoveradio VERSION 0.0.1 LANGUAGES CXX)

add_definitions(-DWINVER=0x0A00)
add_definitions(-D_WIN32_WINNT=0x0A00)
add_definitions(-DUSE_NEW_PLAYER_CONTROLLER)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Qt6
find_package(Qt6 REQUIRED COMPONENTS Widgets Network Multimedia Core Sql Concurrent Svg WebSockets)


# ====== 领域层：通用播放模型 + 状态机 + Session 管理 + 事件总线 + 重试策略 + 播放队列 ======
set(DOMAIN_SOURCES
    src/domain/PlaybackModels.cpp
    src/domain/PlaybackSession.cpp
    src/domain/PlaybackStateMachine.cpp
    src/domain/PlaybackSessionManager.cpp
    src/domain/PlaybackEventBus.cpp
)
set(DOMAIN_HEADERS
    src/domain/PlaybackModels.h
    src/domain/PlaybackSession.h
    src/domain/PlaybackStateMachine.h
    src/domain/PlaybackSessionManager.h
    src/domain/RetryPolicy.h
    src/domain/PlaybackEventBus.h
    src/domain/PlaylistQueue.h
)

# ====== 应用层：PlayerController 编排器 + SyncCoordinator 跨端同步 + ApplicationContext 依赖注入容器 + PlayHistoryReporter 播放历史上报 ======
set(APPLICATION_SOURCES
    src/application/PlayerController.cpp
    src/application/SyncCoordinator.cpp
    src/application/ApplicationContext.cpp
    src/application/PlayHistoryReporter.cpp
)
set(APPLICATION_HEADERS
    src/application/PlayerController.h
    src/application/SyncCoordinator.h
    src/application/ApplicationContext.h
    src/application/PlayHistoryReporter.h
)

# ====== 仓储层：URL 获取 + 音质降级 + 多音源 + 错误转换 + SQLite Repository ======
set(REPOSITORY_SOURCES
    src/repository/PlaybackRepository.cpp
    src/repository/SqliteRepository.cpp
    src/repository/PlayHistoryRepository.cpp
    src/repository/SearchHistoryRepository.cpp
    src/repository/PlayStateRepository.cpp
    src/repository/MusicCacheRepository.cpp
    src/repository/CookieRepository.cpp
    src/repository/LocalMusicRepository.cpp
)
set(REPOSITORY_HEADERS
    src/repository/PlaybackRepository.h
    src/repository/SqliteRepository.h
    src/repository/PlayHistoryRepository.h
    src/repository/SearchHistoryRepository.h
    src/repository/PlayStateRepository.h
    src/repository/MusicCacheRepository.h
    src/repository/CookieRepository.h
    src/repository/LocalMusicRepository.h
)

# ====== 核心层：网络 + 主题 + 歌词解析 + 音频引擎 + 线程基础设施 + 图片加载 + 缓存 ======
set(CORE_SOURCES
    src/core/network/NetworkService.cpp
    src/core/network/HttpClient.cpp
    src/core/theme/ThemeManager.cpp
    src/core/lyric/LyricParser.cpp
    src/core/audio/AudioEngine.cpp
    src/core/thread/WorkerThread.cpp
    src/core/thread/NetworkWorker.cpp
    src/core/image/ImageLoader.cpp
    src/core/cache/LyricCache.cpp
    src/core/utils/MemoryMonitor.cpp
)
set(CORE_HEADERS
    src/core/network/NetworkService.h
    src/core/network/NetworkTypes.h
    src/core/network/HttpClient.h
    src/core/network/RequestContext.h
    src/core/theme/ThemeManager.h
    src/core/lyric/LyricParser.h
    src/core/audio/AudioEngine.h
    src/core/thread/WorkerThread.h
    src/core/thread/NetworkWorker.h
    src/core/image/ImageLoader.h
    src/core/cache/LyricCache.h
    src/core/startup/StartupCoordinator.h
    src/core/utils/MemoryMonitor.h
)

# ====== Service 层：搜索业务编排 ======
set(SERVICE_SOURCES
    src/service/search/SearchService.cpp
    src/service/download/DownloadTask.cpp
    src/service/download/DownloadManager.cpp
    src/service/sync/SyncClient.cpp
    src/service/config/JsonConfigProvider.cpp
    src/service/config/ConfigService.cpp
    src/service/analytics/PlaybackStatsService.cpp
    src/service/updater/AutoUpdater.cpp
    src/service/local/LocalMusicScanner.cpp
    src/service/offline/LocalCache.cpp
    src/service/offline/LocalSearch.cpp
    src/service/offline/BoostSearchEngine.cpp
    src/service/offline/OfflineModeManager.cpp
    src/service/playlist/PlaylistService.cpp
    src/service/like/LikeService.cpp
)
set(SERVICE_HEADERS
    src/service/search/SearchService.h
    src/service/download/DownloadTask.h
    src/service/download/DownloadManager.h
    src/service/sync/SyncClient.h
    src/service/config/IConfigProvider.h
    src/service/config/JsonConfigProvider.h
    src/service/config/ConfigService.h
    src/service/analytics/PlaybackStatsService.h
    src/service/updater/AutoUpdater.h
    src/service/local/LocalMusicScanner.h
    src/service/offline/LocalCache.h
    src/service/offline/LocalSearch.h
    src/service/offline/BoostSearchEngine.h
    src/service/offline/OfflineModeManager.h
    src/service/playlist/PlaylistService.h
    src/service/like/LikeService.h
)

# ====== UI 层：公共组件 (SC* 系列) ======
set(UI_WIDGETS_SOURCES
    src/ui/widgets/SCVinylWidget.cpp
    src/ui/widgets/SCToastWidget.cpp
    src/ui/animation/SCAnimation.cpp
    src/ui/widgets/cards/SCSongCard.cpp
    src/ui/widgets/cards/SCPlaylistCard.cpp
    src/ui/widgets/cards/SCQuickCard.cpp
    src/ui/widgets/FlowLayout.cpp
    src/ui/menu/SongContextMenu.cpp
)
set(UI_WIDGETS_HEADERS
    src/ui/widgets/SCGlassWidget.h
    src/ui/widgets/SCButton.h
    src/ui/widgets/SCCard.h
    src/ui/widgets/SCNavigationItem.h
    src/ui/widgets/SCTag.h
    src/ui/widgets/SCProgressBar.h
    src/ui/widgets/SCAlbumCover.h
    src/ui/widgets/SCAlbumCover.cpp
    src/ui/widgets/SCSectionTitle.h
    src/ui/widgets/SCSearchBar.h
    src/ui/widgets/SCVinylWidget.h
    src/ui/widgets/SCPlayerControls.h
    src/ui/widgets/SCToastWidget.h
    src/ui/widgets/FlowLayout.h
    src/ui/animation/SCAnimation.h
    src/ui/widgets/cards/SCSongCard.h
    src/ui/widgets/cards/SCPlaylistCard.h
    src/ui/widgets/cards/SCQuickCard.h
    src/ui/menu/SongContextMenu.h
)
# ====== UI 层：页面组件 (首页/登录/搜索/歌单/喜欢/历史/设置) ======
set(UI_PAGES_SOURCES
    src/ui/MainWindow.cpp
    src/ui/NavigationManager.cpp
    src/ui/ImmersivePlayerWidget.cpp
    src/ui/login/LoginWidget.cpp
    src/ui/HomeWidget.cpp
    src/ui/SearchWidget.cpp
    src/ui/PlaylistWidget.cpp
    src/ui/PlaylistDetailWidget.cpp
    src/ui/PlaylistModel.cpp
    src/ui/PlaylistDelegate.cpp
    src/ui/HistoryWidget.cpp
    src/ui/LikesWidget.cpp
    src/ui/LocalMusicWidget.cpp
    src/ui/SettingsWidget.cpp
    src/ui/download/DownloadWidget.cpp
)
set(UI_PAGES_HEADERS
    src/ui/MainWindow.h
    src/ui/NavigationManager.h
    src/ui/ImmersivePlayerWidget.h
    src/ui/login/LoginWidget.h
    src/ui/HomeWidget.h
    src/ui/SearchWidget.h
    src/ui/PlaylistWidget.h
    src/ui/PlaylistDetailWidget.h
    src/ui/PlaylistModel.h
    src/ui/PlaylistDelegate.h
    src/ui/HistoryWidget.h
    src/ui/LikesWidget.h
    src/ui/LocalMusicWidget.h
    src/ui/SettingsWidget.h
    src/ui/download/DownloadWidget.h
)
# ====== UI 层：播放器/歌词 (PlayerBar/LyricOverlay/FullScreenLyric) ======
set(UI_PLAYER_SOURCES
    src/ui/playbar/PlayerBar.cpp
    src/ui/playbar/LyricOverlay.cpp
    src/ui/playbar/FullScreenLyricWidget.cpp
    src/ui/playbar/LyricCanvas.cpp
    src/ui/playbar/PlaylistMenu.cpp
)
set(UI_PLAYER_HEADERS
    src/ui/playbar/PlayerBar.h
    src/ui/playbar/LyricOverlay.h
    src/ui/playbar/FullScreenLyricWidget.h
    src/ui/playbar/LyricCanvas.h
    src/ui/playbar/PlaylistMenu.h
)
# ====== UI 层：跨端同步 (ContinuePlaybackDialog) ======
set(UI_SYNC_SOURCES
    src/ui/sync/ContinuePlaybackDialog.cpp
)
set(UI_SYNC_HEADERS
    src/ui/sync/ContinuePlaybackDialog.h
)
# ====== UI 层：系统服务 (托盘/快捷键) ======
set(UI_SYS_SOURCES
    src/ui/TrayManager.cpp
    src/ui/HotkeyManager.cpp
)
set(UI_SYS_HEADERS
    src/ui/TrayManager.h
    src/ui/HotkeyManager.h
)

set(ALL_SOURCES
    src/main.cpp
    ${DOMAIN_SOURCES}
    ${APPLICATION_SOURCES}
    ${REPOSITORY_SOURCES}
    ${CORE_SOURCES}
    ${SERVICE_SOURCES}
    ${UI_WIDGETS_SOURCES}
    ${UI_PAGES_SOURCES} ${UI_PLAYER_SOURCES} ${UI_SYNC_SOURCES} ${UI_SYS_SOURCES}
    ${DOMAIN_HEADERS}
    ${APPLICATION_HEADERS}
    ${REPOSITORY_HEADERS}
    ${CORE_HEADERS}
    ${SERVICE_HEADERS}
    ${UI_WIDGETS_HEADERS}
    ${UI_PAGES_HEADERS} ${UI_PLAYER_HEADERS} ${UI_SYNC_HEADERS} ${UI_SYS_HEADERS}
    res/resources.qrc
)

add_executable(${PROJECT_NAME} ${ALL_SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE src src/utils)

target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Widgets
    Qt6::Network
    Qt6::Multimedia
    Qt6::Core
    Qt6::Sql
    Qt6::Concurrent
    Qt6::Svg
    Qt6::WebSockets
)


file(COPY res/theme DESTINATION ${CMAKE_BINARY_DIR}/res)

# ★ P2修复：设计令牌 → QSS 自动生成（原则四/九）
# 运行: cmake --build build --target generate_qss
# CI 检查: python scripts/generate_qss.py --check
find_program(PYTHON3 python3 python)
if(PYTHON3)
    add_custom_target(generate_qss
        COMMAND ${PYTHON3} "${CMAKE_SOURCE_DIR}/scripts/generate_qss.py"
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        COMMENT "Generating QSS from tokens.scss.json..."
        VERBATIM
    )
    add_custom_target(check_qss
        COMMAND ${PYTHON3} "${CMAKE_SOURCE_DIR}/scripts/generate_qss.py" --check
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        COMMENT "Checking QSS sync with tokens.scss.json..."
        VERBATIM
    )
endif()

if(WIN32)
    set_target_properties(${PROJECT_NAME} PROPERTIES WIN32_EXECUTABLE TRUE)
    target_link_libraries(${PROJECT_NAME} PRIVATE dwmapi)

    # 编译后自动复制 Qt6 运行时 DLL / 插件（windeployqt）
    set(DEPLOY_DIR "$<TARGET_FILE_DIR:${PROJECT_NAME}>")
    set(WIN_DEPLOY "${QT6_INSTALL_PREFIX}/bin/windeployqt.exe")
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND "${WIN_DEPLOY}" "$<TARGET_FILE:${PROJECT_NAME}>"
                --dir "${DEPLOY_DIR}"
                --release
                --qmldir "${CMAKE_SOURCE_DIR}/src"
                --no-translations
                --no-system-d3d-compiler
                --no-virtualkeyboard
                --no-opengl-sw
        COMMENT "Deploying Qt6 runtime (windeployqt)..."
    )
endif()

# ====== 测试基础设施（对齐 docs/12_testing.md） ======
enable_testing()
add_subdirectory(tests)
