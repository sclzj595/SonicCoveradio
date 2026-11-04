#include "HotkeyManager.h"
#include <QApplication>
#include <QWidget>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

HotkeyManager::HotkeyManager(QObject* parent)
    : QObject(parent)
{
    qApp->installNativeEventFilter(this);
}

HotkeyManager::~HotkeyManager()
{
    unregisterAll();
    qApp->removeNativeEventFilter(this);
}

void HotkeyManager::registerMediaKeys()
{
#ifdef Q_OS_WIN
    auto tw = qApp->topLevelWidgets();
    if (tw.isEmpty()) return;
    HWND hwnd = reinterpret_cast<HWND>(tw.value(0)->winId());
    if (!hwnd) return;
    // Media play/pause → VK_MEDIA_PLAY_PAUSE (0xB3)
    RegisterHotKey(hwnd, m_hotkeyPlay, 0, 0xB3);
    // Media next → VK_MEDIA_NEXT_TRACK (0xB0)
    RegisterHotKey(hwnd, m_hotkeyNext, 0, 0xB0);
    // Media prev → VK_MEDIA_PREV_TRACK (0xB1)
    RegisterHotKey(hwnd, m_hotkeyPrev, 0, 0xB1);
#endif
}

void HotkeyManager::registerDefaultShortcuts()
{
#ifdef Q_OS_WIN
    auto tw = qApp->topLevelWidgets();
    if (tw.isEmpty()) return;
    HWND hwnd = reinterpret_cast<HWND>(tw.value(0)->winId());
    if (!hwnd) return;
    RegisterHotKey(hwnd, m_hotkeyPlayPause,   MOD_CONTROL, 0x20); // Ctrl + Space
    RegisterHotKey(hwnd, m_hotkeyNextTrack,   MOD_CONTROL, 0x27); // Ctrl + →
    RegisterHotKey(hwnd, m_hotkeyPrevTrack,   MOD_CONTROL, 0x25); // Ctrl + ←
    RegisterHotKey(hwnd, m_hotkeyVolUp,       MOD_CONTROL, 0x26); // Ctrl + ↑
    RegisterHotKey(hwnd, m_hotkeyVolDown,     MOD_CONTROL, 0x28); // Ctrl + ↓
    RegisterHotKey(hwnd, m_hotkeyMute,        MOD_CONTROL, 0x4D); // Ctrl + M
    RegisterHotKey(hwnd, m_hotkeyToggleLyric, MOD_CONTROL, 0x4C); // Ctrl + L
    RegisterHotKey(hwnd, m_hotkeyOpenSettings,MOD_CONTROL, 0xBC); // Ctrl + ,
#endif
}

void HotkeyManager::unregisterAll()
{
#ifdef Q_OS_WIN
    auto tw = qApp->topLevelWidgets();
    if (tw.isEmpty()) return;
    HWND hwnd = reinterpret_cast<HWND>(tw.value(0)->winId());
    if (!hwnd) return;
    UnregisterHotKey(hwnd, m_hotkeyPlay);
    UnregisterHotKey(hwnd, m_hotkeyNext);
    UnregisterHotKey(hwnd, m_hotkeyPrev);
    UnregisterHotKey(hwnd, m_hotkeyPlayPause);
    UnregisterHotKey(hwnd, m_hotkeyNextTrack);
    UnregisterHotKey(hwnd, m_hotkeyPrevTrack);
    UnregisterHotKey(hwnd, m_hotkeyVolUp);
    UnregisterHotKey(hwnd, m_hotkeyVolDown);
    UnregisterHotKey(hwnd, m_hotkeyMute);
    UnregisterHotKey(hwnd, m_hotkeyToggleLyric);
    UnregisterHotKey(hwnd, m_hotkeyOpenSettings);
#endif
}

QStringList HotkeyManager::detectConflicts()
{
    QStringList conflicts;
#ifdef Q_OS_WIN
    auto tw = qApp->topLevelWidgets();
    if (tw.isEmpty()) return conflicts;
    HWND hwnd = reinterpret_cast<HWND>(tw.value(0)->winId());
    if (!hwnd) return conflicts;
    struct { int id; int vk; const char* name; } keys[] = {
        { m_hotkeyPlay, 0xB3, "播放/暂停 (VK_MEDIA_PLAY_PAUSE)" },
        { m_hotkeyNext, 0xB0, "下一首 (VK_MEDIA_NEXT_TRACK)" },
        { m_hotkeyPrev, 0xB1, "上一首 (VK_MEDIA_PREV_TRACK)" },
    };
    for (const auto& k : keys) {
        UnregisterHotKey(hwnd, k.id);
        BOOL ok = RegisterHotKey(hwnd, k.id, 0, k.vk);
        if (!ok) conflicts.append(QString::fromUtf8(k.name));
    }
    // 重新注册
    registerMediaKeys();
#else
    Q_UNUSED(nullptr);
#endif
    return conflicts;
}

bool HotkeyManager::nativeEventFilter(const QByteArray&, void* message, qintptr*)
{
#ifdef Q_OS_WIN
    MSG* msg = static_cast<MSG*>(message);
    if (msg->message == WM_HOTKEY) {
        int id = static_cast<int>(msg->wParam);
        if (id == m_hotkeyPlay)            emit playPause();
        else if (id == m_hotkeyNext)       emit next();
        else if (id == m_hotkeyPrev)       emit previous();
        else if (id == m_hotkeyPlayPause)  emit playPause();
        else if (id == m_hotkeyNextTrack)  emit next();
        else if (id == m_hotkeyPrevTrack)  emit previous();
        else if (id == m_hotkeyVolUp)      emit volumeUp();
        else if (id == m_hotkeyVolDown)    emit volumeDown();
        else if (id == m_hotkeyMute)       emit mute();
        else if (id == m_hotkeyToggleLyric)emit toggleLyric();
        else if (id == m_hotkeyOpenSettings)emit openSettings();
        return true;
    }
#else
    Q_UNUSED(message);
#endif
    return false;
}
