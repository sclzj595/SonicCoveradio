/**
 * @file LyricOverlay.h
 * @brief 悬浮歌词顶层窗口
 *
 * 职责：
 *   - 悬浮显示歌词（磨砂背景 + 高亮效果）
 *   - 支持拖动（鼠标拖拽移动位置）
 *   - 支持透明度调节（滑块控制）
 *   - 响应主题切换，动态调整颜色
 *
 * 设计模式：
 *   - Observer Pattern：监听 ThemeManager::themeChanged 信号
 *   - Decorator Pattern：通过透明度和拖动功能增强歌词显示
 */

#pragma once

#include <QWidget>
#include <QLabel>
#include <QVBoxLayout>
#include <QList>
#include <QTimer>
#include <QMouseEvent>
#include <QSlider>
#include "core/lyric/LyricParser.h"  // 共享 LyricLine 结构 + 解析逻辑

class ThemeManager;

/**
 * @class LyricOverlay
 * @brief 悬浮歌词顶层窗口
 *
 * 核心特性：
 * - 磨砂深色基底 + 静谧橙歌词高亮
 * - 可拖动（鼠标拖拽移动位置）
 * - 透明度可调节（滑块控制，0~100%）
 * - 多行歌词同时显示，当前行居中高亮
 * - 主题感知颜色（surface、text、text.dim、brand.orange）
 */
class LyricOverlay : public QWidget
{
    Q_OBJECT

public:
    /**
     * @brief 构造函数
     * @param themeManager 主题管理器（必非空）
     * @param parent 父对象
     */
    explicit LyricOverlay(ThemeManager* themeManager, QWidget* parent = nullptr);

    /**
     * @brief 设置歌词文本（解析为多行）
     * @param lrcText 歌词文本
     */
    void setLyric(const QString& lrcText);

    /**
     * @brief 设置当前播放时间（更新高亮行）
     * @param seconds 当前时间（秒）
     */
    void setCurrentTime(double seconds);

    /**
     * @brief 设置透明度
     * @param percent 透明度百分比（0~100）
     */
    void setTransparency(int percent);

protected:
    /**
     * @brief 鼠标按下事件（开始拖动）
     * @param e 鼠标事件
     */
    void mousePressEvent(QMouseEvent* e) override;

    /**
     * @brief 鼠标移动事件（拖动窗口）
     * @param e 鼠标事件
     */
    void mouseMoveEvent(QMouseEvent* e) override;

    /**
     * @brief 绘制事件（绘制磨砂背景和歌词）
     * @param e 绘制事件
     */
    void paintEvent(QPaintEvent* e) override;

private:
    QList<LyricLine> m_lines;         ///< 歌词行列表
    int m_currentIndex = -1;          ///< 当前高亮行索引
    int m_opacity = 90;               ///< 透明度（0~100）
    QPoint m_dragPos;                 ///< 拖动起始位置
    QSlider* m_opacitySlider = nullptr; ///< 透明度调节滑块
    ThemeManager* m_themeManager = nullptr; ///< 主题管理器
};