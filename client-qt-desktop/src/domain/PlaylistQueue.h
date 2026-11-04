#pragma once

#include "domain/PlaybackModels.h"
#include <QVector>
#include <QRandomGenerator>

/**
 * @brief 播放队列（Domain 层，纯数据逻辑，无 QObject）
 *
 * Phase 3 重构：使用 Song 领域对象替代裸 QJsonObject/QJsonArray
 *
 * 职责：
 *  - 管理播放队列（QVector<Song>）+ 当前索引
 *  - 根据播放模式计算下一首/上一首索引
 *  - 提供 findSong 去重查询
 *
 * 播放模式：
 *  - 0 = 顺序播放（到末尾停止）
 *  - 1 = 单曲循环
 *  - 2 = 随机播放
 */
class PlaylistQueue
{
public:
    /// 设置整个队列并定位到 startIndex
    void setQueue(const QVector<Song>& tracks, int startIndex)
    {
        m_queue = tracks;
        m_index = (startIndex >= 0 && startIndex < tracks.size()) ? startIndex : -1;
    }

    /// 单曲加入队列（清空原有）
    void setSingle(const Song& song)
    {
        int found = findSong(song.musicId);
        if (found >= 0) {
            m_index = found;
        } else {
            m_queue.clear();
            m_queue.append(song);
            m_index = 0;
        }
    }

    /// 追加一首到队列末尾
    void append(const Song& song) { m_queue.append(song); }

    /// 插入到当前曲之后（"下一首播放"功能）
    /// D-2-C 策略：去重 + 返回是否发生了移动
    /// @return true 表示歌曲已在队列中并被移动到当前曲之后（UI 应 Toast 提示）
    /// @return false 表示歌曲是新插入的（无 Toast 提示）
    bool insertAfterCurrent(const Song& song) {
        int found = findSong(song.musicId);
        if (found >= 0) {
            if (found == m_index) return false;      // 已是当前曲，无操作
            if (found == m_index + 1) return false;  // 已在下一首位置，无操作
            m_queue.removeAt(found);
            int insertPos = m_index + 1;
            if (found < insertPos) --insertPos;      // 移除旧位置后修正插入点
            m_queue.insert(insertPos, song);
            return true;  // 发生了移动
        }
        if (m_index < 0) {
            m_queue.append(song);
            m_index = 0;
        } else {
            m_queue.insert(m_index + 1, song);
        }
        return false;
    }

    /// 清空队列
    void clear() { m_queue.clear(); m_index = -1; }

    /// 移除指定索引的歌曲，更新当前索引
    void removeAt(int index)
    {
        if (index < 0 || index >= m_queue.size()) return;
        m_queue.removeAt(index);
        if (m_index == index) {
            m_index = m_queue.isEmpty() ? -1 : qMin(index, m_queue.size() - 1);
        } else if (m_index > index) {
            --m_index;
        }
    }

    /// 当前歌曲
    Song current() const
    {
        if (m_index >= 0 && m_index < m_queue.size())
            return m_queue[m_index];
        return {};
    }

    int currentIndex() const { return m_index; }
    int size() const { return m_queue.size(); }
    bool isEmpty() const { return m_queue.isEmpty(); }
    const QVector<Song>& tracks() const { return m_queue; }

    /// 按模式计算下一首索引，返回 -1 表示无可播放
    int nextIndex(int mode) const
    {
        if (m_queue.isEmpty() || m_index < 0) return -1;
        if (mode == 2) return pickRandom();
        if (m_index < m_queue.size() - 1) return m_index + 1;
        return 0;
    }

    /// 按模式计算上一首索引
    int prevIndex(int mode) const
    {
        if (m_queue.isEmpty() || m_index < 0) return -1;
        if (mode == 2)      return pickRandom();
        if (m_index > 0)    return m_index - 1;
        return m_queue.size() - 1;
    }

    /// 移动索引到指定位置
    void moveTo(int index)
    {
        if (index >= 0 && index < m_queue.size()) m_index = index;
    }

    /// 按 musicId 查找，未找到返回 -1
    int findSong(qint64 musicId) const
    {
        for (int i = 0; i < m_queue.size(); ++i) {
            if (m_queue[i].musicId == musicId)
                return i;
        }
        return -1;
    }

private:
    int pickRandom() const
    {
        if (m_queue.size() <= 1) return m_index;
        int r;
        do { r = QRandomGenerator::global()->bounded(m_queue.size()); } while (r == m_index);
        return r;
    }

    QVector<Song> m_queue;
    int m_index = -1;
};
