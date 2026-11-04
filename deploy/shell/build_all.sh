#!/usr/bin/env bash
# ============================================================
# SonicCoveradio 一键打包脚本
#   - 后端 SpringBoot (Maven)
#   - Node 中间层 (Docker 镜像)
#   - Vue Web (Vite build)
#   - Qt 客户端 (CMake Release)
#   - 小程序 (依赖微信开发者工具 CLI，需手动触发)
# ============================================================
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT_DIR"

echo "======== [1/4] 打包 SpringBoot 后端 ========"
cd backend-springboot/demo
mvn -DskipTests clean package
cd "$ROOT_DIR"

echo "======== [2/4] 构建 Node 中间层 Docker 镜像 ========"
docker build -t soniccoveradio/netease-proxy:latest ./NeteaseCloudMusicApi

echo "======== [3/4] 打包 Vue Web 静态资源 ========"
cd frontend-vue-web
[ -d node_modules ] || npm install
npm run build
cd "$ROOT_DIR"

echo "======== [4/4] 打包 Qt 客户端 (CMake Release) ========"
mkdir -p client-qt-desktop/build
cd client-qt-desktop/build
cmake -DCMAKE_BUILD_TYPE=Release ..
cmake --build . --config Release -j
cd "$ROOT_DIR"

echo "======== 完成 ========"
echo "产物位置："
echo "  - backend-springboot/demo/target/*.jar"
echo "  - soniccoveradio/netease-proxy:latest (Docker 镜像)"
echo "  - frontend-vue-web/dist/"
echo "  - client-qt-desktop/build/SonicCoveradio.exe"
echo "  - 小程序：请用微信开发者工具打开 mini-program-wechat 上传"
