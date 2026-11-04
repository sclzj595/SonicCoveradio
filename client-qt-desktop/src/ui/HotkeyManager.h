#pragma once

#include <QObject>
#include <QAbstractNativeEventFilter>
#include <functional>

/**
 * 全局快捷键管理器（Windows RegisterHotKey）
 *
 * 注册媒体键：Play/Pause、Next、Previous
 */
class HotkeyManager : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(HotkeyManager)

public:
    explicit HotkeyManager(QObject* parent = nullptr);
    ~HotkeyManager();

    void registerMediaKeys();
    void registerDefaultShortcuts();
    void unregisterAll();

    /// P2: 检测快捷键冲突（Windows 返回注册失败的热键描述列表）
    QStringList detectConflicts();

signals:
    void playPause();
    void next();
    void previous();
    void volumeUp();
    void volumeDown();
    void mute();
    void toggleLyric();
    void openSettings();

protected:
    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;

private:
    int m_hotkeyPlay  = 1;
    int m_hotkeyNext  = 2;
    int m_hotkeyPrev  = 3;

    // 应用默认组合键 ID
    int m_hotkeyPlayPause  = 10;
    int m_hotkeyNextTrack  = 11;
    int m_hotkeyPrevTrack  = 12;
    int m_hotkeyVolUp      = 13;
    int m_hotkeyVolDown    = 14;
    int m_hotkeyMute       = 15;
    int m_hotkeyToggleLyric= 16;
    int m_hotkeyOpenSettings=17;
};
