#!/usr/bin/env bash
# ============================================================
# SonicCoveradio 生产发布自动化脚本
#   1. 推送 Docker 镜像到私有仓库
#   2. 上传 Vue Web 静态资源到 CDN
#   3. 远程拉起 docker-compose
#   4. Qt 安装包上传到 GitHub Release (按需)
# ============================================================
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT_DIR"

REGISTRY="${REGISTRY:-registry.example.com}"
RELEASE_VERSION="${RELEASE_VERSION:-$(date +%Y%m%d-%H%M)}"

echo "======== [1/3] 推送 Docker 镜像 ========"
docker tag soniccoveradio/netease-proxy:latest "$REGISTRY/soniccoveradio/netease-proxy:$RELEASE_VERSION"
docker push "$REGISTRY/soniccoveradio/netease-proxy:$RELEASE_VERSION"

echo "======== [2/3] 上传 Vue 静态资源到 CDN ========"
if command -v aws >/dev/null 2>&1; then
    aws s3 sync frontend-vue-web/dist/ s3://soniccoveradio-cdn/web/ --delete
else
    echo "[skip] aws CLI 未安装，请手动上传 frontend-vue-web/dist/"
fi

echo "======== [3/3] 远程拉起 docker-compose ========"
echo "[TODO] 通过 ssh 在生产服务器执行："
echo "  cd /opt/soniccoveradio && git pull && docker-compose -f deploy/docker-compose.yml up -d"

echo "======== 发布完成: $RELEASE_VERSION ========"
