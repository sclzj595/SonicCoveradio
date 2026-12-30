# SonicCoveradio 微信小程序

## 概述

SonicCoveradio 微信小程序是跨端生态的移动端入口，与 Vue Web 和 Qt Desktop 保持一致的功能、UI 设计和用户体验。

## 技术栈

| 层级 | 技术 |
|------|------|
| 框架 | 微信小程序原生 |
| 语言 | TypeScript |
| 状态管理 | Pinia 风格自定义 Store |
| 播放器 | wx.createInnerAudioContext |

## 功能矩阵

| 功能 | 优先级 |
|------|--------|
| 网易云登录 | P0 |
| 首页推荐 | P0 |
| 音乐搜索 | P0 |
| 播放控制 | P0 |
| 播放模式（顺序/循环/随机） | P0 |
| 播放队列 | P0 |
| 收藏/喜欢 | P0 |
| 播放历史 | P1 |
| 歌单管理 | P1 |
| 跨设备同步 | P1 |
| 倍速播放 | P1 |
| 歌词显示 | P1 |
| 沉浸式播放器 | P1 |
| 暗色主题 | P2 |

## 设计令牌

与 Vue/Qt 对齐的设计系统：

- **颜色**：Primary #6366f1 / #818cf8
- **间距**：xs=4, sm=8, md=16, lg=24, xl=32, xxl=48
- **圆角**：sm=8, md=12, lg=16, xl=24, full=9999
- **动画**：fast=100ms, normal=200ms, slow=300ms, breathing=1200ms

## 项目结构

mini-program-wechat/
├── app.ts/js/json/wxss      # 全局配置
├── project.config.json      # 开发者工具配置
├── sitemap.json             # 站点地图
├── types/index.ts           # 类型定义（对齐 Vue）
├── utils/
│   ├── request.ts           # 网络请求封装
│   ├── format.ts            # 格式化工具
│   ├── lrc.ts               # 歌词解析
│   └── store.ts             # 状态管理基类
├── stores/
│   ├── player.ts            # 播放器状态
│   ├── auth.ts              # 认证状态
│   └── theme.ts             # 主题状态
├── api/                     # API 模块（对齐 Vue）
├── components/
│   ├── PlayerBar            # 底部播放控制栏
│   ├── ImmersivePlayer      # 沉浸式播放器
│   ├── SongRow              # 歌曲列表项
│   ├── AppHeader            # 页面头部
│   └── Toast                # 提示组件
├── pages/
│   ├── login/netease        # 登录页
│   ├── home                 # 首页
│   ├── search               # 搜索页
│   ├── playlists            # 歌单列表
│   ├── playlist-detail      # 歌单详情
│   ├── likes                # 收藏页
│   ├── history              # 历史页
│   └── settings             # 设置页
└── images/                  # 图标资源

## 路由配置

| 页面 | 路径 |
|------|------|
| 登录 | /pages/login/netease/index |
| 首页 | /pages/home/index |
| 搜索 | /pages/search/index |
| 歌单 | /pages/playlists/index |
| 歌单详情 | /pages/playlist-detail/index |
| 收藏 | /pages/likes/index |
| 历史 | /pages/history/index |
| 设置 | /pages/settings/index |

## 对齐要求

### 与 Vue Web 对齐
- 路由结构一致
- API 接口一致
- 类型定义一致
- UI 设计令牌一致

### 与 Qt Desktop 对齐
- 播放控制逻辑一致
- 播放模式行为一致
- 黑胶唱片动画效果一致
- 歌词高亮效果一致

## 启动方式

1. 复制 `project.config.example.json` 为 `project.config.json`，填入自己的微信小程序测试号 AppID（该文件与 `project.private.config.json` 已加入 `.gitignore`，不要提交）。
2. 需要真机/测试号能力时，在本地 `src/manifest.json` 的 `mp-weixin.appid` 填入自己的 AppID（仓库默认留空，勿提交）。
3. 使用微信开发者工具打开项目目录即可运行开发环境。
