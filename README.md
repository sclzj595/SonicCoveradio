# SonicCoveradio

> 辣子鸡的 Music · 全端音乐平台

一套 SpringBoot 后端 + Vue Web + Qt C++ 桌面客户端 + 微信小程序 + Node 网易云中间层的全链路音乐平台。

## 仓库结构

| 目录 | 说明 |
|---|---|
| `docx/` | 需求文档（基础 + 增补 + 项目结构） |
| `sql/` | 数据库初始化脚本 |
| `deploy/` | Docker / Nginx / Shell 部署资源 |
| `backend-springboot/` | 主业务后端 SpringBoot 2.7.6 |
| `NeteaseCloudMusicApi/` | Node.js 网易云代理中间层（复用 Mineradio 源码） |
| `frontend-vue-web/` | Vue3 + Vite5 PC 网页端 |
| `client-qt-desktop/` | Qt6.5 C++ 桌面客户端 |
| `mini-program-wechat/` | 微信原生小程序 |
| `3rdParty/Mineradio/` | Mineradio 上游源码（参考用，不直接修改） |

## 启动顺序

1. `cd deploy && docker-compose up -d`（启动 MySQL / Redis / MinIO / Node 中间层）
2. 启动 `backend-springboot`（IDEA 内运行 `SonicCoveradioApplication`）
3. 启动 `frontend-vue-web`（`npm install && npm run dev`）
4. 启动 `client-qt-desktop`（CMake Build & Run）
5. 微信开发者工具打开 `mini-program-wechat`

## 文档导航

- [需求 1 · 基础完整需求报告](docx/需求1.md)
- [需求补充 · Node 网易云中间层增补](docx/需求补充.md)
- [项目结构](docx/项目结构.md)

## 验收指标

| 项 | 指标 |
|---|---|
| Qt 客户端前台内存 | ≤ 130MB |
| Qt 客户端后台托盘静默播放 | ≤ 70MB |
| RedisSearch 搜索平均响应 | ≤ 50ms |
| 跨端播放状态同步延迟 | ≤ 1s |
| 网易云扫码登录全流程 | ≤ 400ms |
| Node 中间层单首音源 / 歌词解析 | ≤ 200ms |
| 全端浅色 / 深色双主题 | 一键切换 |
