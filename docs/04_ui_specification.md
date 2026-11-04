# SonicCoveradio UI 规范

## 概述

本文档指定了 SonicCoveradio 全端 UI 组件库的视觉设计、交互模式和技术实现标准。

---

## 设计理念

### 原生品质 · 沉浸式交互

UI 组件库严格遵循"iOS 级品质 + 桌面原生性能"的设计理念。所有视觉和交互设计都围绕这一核心展开。

### 视觉语言

- **毛玻璃基底**：透明、高品质质感（iOS17 风格）
- **发光边缘点缀**：微妙的发光效果用于强调
- **一致的设计令牌**：颜色、间距、圆角统一管理

### 交互灵魂

- **呼吸效果**：微妙的悬停、脉冲和弹跳动画
- **平滑过渡**：60fps 动画性能
- **即时反馈**：对用户操作的清晰视觉响应

---

## 设计令牌

### 颜色系统

| 颜色角色 | 语义 | 亮色主题 | 暗色主题 |
|----------|------|----------|----------|
| `Primary` | 主品牌色 | `#6366f1` | `#818cf8` |
| `PrimaryHover` | 悬停主色 | `#818cf8` | `#a5b4fc` |
| `Secondary` | 次要色 | `#64748b` | `#94a3b8` |
| `Success` | 成功状态 | `#10b981` | `#34d399` |
| `Warning` | 警告状态 | `#f59e0b` | `#fbbf24` |
| `Error` | 错误状态 | `#ef4444` | `#f87171` |
| `Info` | 信息 | `#3b82f6` | `#60a5fa` |
| `TextPrimary` | 主要文字 | `#1c1c1e` | `#f5f5f7` |
| `TextSecondary` | 次要文字 | `#86868b` | `#8e8e93` |
| `TextTertiary` | 三级文字 | `#aeaeaf` | `#636366` |
| `Background` | 主背景 | `#ffffff` | `#000000` |
| `Surface` | 表面背景 | `#f2f2f7` | `#1c1c1e` |
| `GlassBackground` | 毛玻璃背景 | `#ffffff` | `#1e293b` |
| `GlassTint` | 毛玻璃着色 | `rgba(28,28,30,65)` | `rgba(255,255,255,40)` |
| `GlowColor` | 发光效果 | `#6366f1` | `#818cf8` |
| `Border` | 边框色 | `#e5e5ea` | `#38383a` |
| `Divider` | 分隔线色 | `#f2f2f7` | `#2c2c2e` |

### 排版

| 令牌 | 值 | 描述 |
|------|-----|------|
| `FontFamily` | 系统默认 | 平台原生字体 |
| `FontSizeXS` | 10px | 特小文字 |
| `FontSizeSM` | 12px | 小文字 |
| `FontSizeMD` | 14px | 普通文字 |
| `FontSizeLG` | 16px | 大文字 |
| `FontSizeXL` | 18px | 特大文字 |
| `FontSizeXXL` | 24px | 标题文字 |
| `FontWeightRegular` | 400 | 常规粗细 |
| `FontWeightMedium` | 500 | 中等粗细 |
| `FontWeightSemibold` | 600 | 半粗体 |

### 间距

| 令牌 | 值 | 描述 |
|------|-----|------|
| `SpacingXS` | 4px | 特小间距 |
| `SpacingSM` | 8px | 小间距 |
| `SpacingMD` | 16px | 普通间距 |
| `SpacingLG` | 24px | 大间距 |
| `SpacingXL` | 32px | 特大间距 |
| `SpacingXXL` | 48px | 区块间距 |

### 圆角

| 令牌 | 值 | 描述 |
|------|-----|------|
| `RadiusNone` | 0px | 直角 |
| `RadiusSM` | 8px | 小圆角 |
| `RadiusMD` | 12px | 普通圆角 |
| `RadiusLG` | 16px | 大圆角 |
| `RadiusXL` | 24px | 特大圆角 |
| `RadiusFull` | 9999px | 药丸形 |

### 阴影

| 令牌 | 值 | 描述 |
|------|-----|------|
| `ShadowSM` | `0 2px 4px rgba(0,0,0,0.05)` | 小阴影 |
| `ShadowMD` | `0 4px 12px rgba(0,0,0,0.08)` | 普通阴影 |
| `ShadowLG` | `0 8px 24px rgba(0,0,0,0.12)` | 大阴影 |
| `ShadowGlow` | `0 0 20px rgba(99,102,241,0.3)` | 发光效果 |

### 动画

| 令牌 | 值 | 描述 |
|------|-----|------|
| `DurationFast` | 100ms | 快速过渡 |
| `DurationNormal` | 200ms | 普通过渡 |
| `DurationSlow` | 300ms | 慢速过渡 |
| `DurationBreathing` | 1200ms | 呼吸周期 |

---

## 毛玻璃实现

### Vue Web

使用 `backdrop-filter` 实现 iOS17 风格毛玻璃：

```css
.glass {
    background: rgba(255, 255, 255, 0.65);
    backdrop-filter: blur(20px) saturate(180%);
    -webkit-backdrop-filter: blur(20px) saturate(180%);
}

.dark .glass {
    background: rgba(30, 41, 59, 0.7);
}
```

### Qt Desktop

由于 QSS 不原生支持 `backdrop-filter`，在 C++ 中实现毛玻璃效果：

1. 在 `SCGlassWidget::paintEvent()` 中捕获底层窗口背景
2. 使用 `QGraphicsBlurEffect` 应用高斯模糊
3. 将模糊后的图像绘制为背景
4. 叠加由 QSS 控制的半透明颜色

**QSS 自定义属性**：

| 属性 | 类型 | 默认值 | 描述 |
|------|------|--------|------|
| `glass-opacity` | double | 0.65 | 背景不透明度 |
| `glass-blur` | int | 20 | 模糊半径（像素） |
| `glass-tint-color` | color | rgba(255,255,255,0.3) | 着色颜色 |

---

## 动画规范

### 动画类型

| 类型 | 触发条件 | 效果 | 曲线 | 时长 |
|------|----------|------|------|------|
| **Glow** | 悬停 / 聚焦 | 发光不透明度和范围变化 | InOutQuad | 200ms |
| **Breathing** | 悬停 | 轻微缩放（1.0 ↔ 1.02） | Sine | 1200ms 循环 |
| **Bounce** | 按下 / 释放 | 按下缩放 0.97，释放回弹到 1.0 | OutElastic | 300ms |
| **Fade** | 页面过渡 | 不透明度变化 | InOutQuad | 200-300ms |
| **Slide** | 页面过渡 | 位置变化 | InOutQuad | 200-300ms |
| **Scale** | 出现 / 消失 | 从 0.9 缩放到 1.0 | OutBack | 300ms |

### 动画状态

```
Idle → Hover → Pressed → Idle
   ↑                   ↓
   └───────────────────┘
```

---

## 核心组件规范

### PlayerBar（播放控制栏）

**特性**：
- 固定在底部，始终可见
- 包含歌曲信息、进度条、播放控制按钮
- 播放模式切换（顺序/单曲循环/随机）
- 音量控制

**状态**：
- Normal：默认状态
- Hover：按钮发光 + 呼吸效果

### ImmersivePlayer（沉浸式播放器）

**特性**：
- 全屏沉浸式播放体验
- 黑胶唱片旋转动画（惯性旋转）
- 歌词高亮显示
- 自动隐藏控件（2秒无操作后隐藏）
- 鼠标移动时淡入控件

**黑胶唱片动画**：
- 播放时逐渐加速旋转
- 暂停时逐渐减速停止
- 呼吸效果（缩放 1.000→1.010 循环，6秒）

**歌词显示**：
- 当前行：增加字重、阴影、发光、字间距
- 其他行：降低不透明度（35%），轻微模糊
- 滚动跟随当前歌词行

### SongRow（歌曲行）

**特性**：
- 显示歌曲信息（封面、标题、歌手、专辑）
- 播放按钮、收藏按钮、更多操作按钮
- 悬停时显示额外操作

**状态**：
- Normal：默认状态
- Hover：背景高亮 + 按钮显示
- Playing：播放中的歌曲高亮

### AppHeader（页面头部）

**特性**：
- 导航链接
- 搜索框
- 用户头像/登录按钮
- 主题切换按钮

---

## 主题系统

### 主题类型

| 主题 | 描述 |
|------|------|
| `Light` | 亮色配色方案 |
| `Dark` | 暗色配色方案 |
| `System` | 跟随系统偏好 |

### 主题切换

**Vue Web**：
1. `theme.js` store 管理主题状态
2. 切换时添加/移除 `dark` 类到 `<html>`
3. CSS 变量自动切换

**Qt Desktop**：
1. `ThemeManager` 管理主题状态
2. 切换时加载对应的 QSS 文件
3. 所有组件监听 `themeChanged()` 信号

### 系统主题适配

- **Windows**：监控注册表主题变化，使用 Windows 11 Mica 效果
- **macOS**：使用 Vibrancy 效果
- **Linux**：GTK 主题集成

---

## 布局系统

### Vue Web

使用 CSS Grid 和 Flexbox 实现响应式布局：

```css
.container {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(280px, 1fr));
    gap: var(--spacing-lg);
}
```

使用 CSS `clamp()` 实现动态响应式：

```css
.title {
    font-size: clamp(1.5rem, 4vw, 2.5rem);
}
```

### Qt Desktop

使用 Qt 内置布局管理器：

- `QVBoxLayout`：垂直布局
- `QHBoxLayout`：水平布局
- `QGridLayout`：网格布局

通过 `QSizePolicy` 实现响应式设计。

---

## 交互规范

### 快捷键

| 快捷键 | 功能 |
|--------|------|
| `Space` | 播放/暂停 |
| `Ctrl + Left` | 上一首 |
| `Ctrl + Right` | 下一首 |
| `Ctrl + Up` | 音量增加 |
| `Ctrl + Down` | 音量减少 |
| `Ctrl + F` | 全屏切换 |
| `Esc` | 退出全屏 |

### 拖拽

- 支持拖拽歌曲到播放列表
- 支持拖拽调整播放列表顺序
- 支持拖拽歌曲文件到应用窗口

---

## 性能要求

- **组件初始化**：每个组件 < 50ms
- **动画性能**：最低 60fps
- **内存使用**：Qt 客户端前台 ≤ 130MB，后台 ≤ 70MB
- **绘制时间**：每帧 < 16ms

---

## 跨平台考虑

| 平台 | 特殊考虑 |
|------|----------|
| **Windows** | DPI 缩放、Mica/Acrylic 效果支持 |
| **macOS** | Vibrancy 效果、圆角、深色模式 |
| **Linux** | GTK 主题集成、Wayland 支持 |

---

## UI 审查清单

- ☑ 使用设计令牌而非硬编码值
- ☑ 遵循动画规范
- ☑ 正确实现毛玻璃效果
- ☑ 支持亮色和暗色主题
- ☑ 有正确的悬停/按下/禁用状态
- ☑ 满足性能要求
- ☑ 支持键盘导航
- ☑ 遵循布局间距规则
- ☑ 在所有目标平台上正常工作
- ☑ 沉浸式播放器实现自动隐藏控件
- ☑ 黑胶唱片有惯性旋转和呼吸效果
- ☑ 歌词有正确的高亮效果