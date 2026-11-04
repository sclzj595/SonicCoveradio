# ============================================================
# SonicCoveradio Node 网易云代理中间层 Docker 镜像
#   - 基础镜像：Node 16 Alpine
#   - 复用 Mineradio NeteaseCloudMusicApi 加密源码（npm 包）
#   - 仅对内网 SpringBoot 开放 7000 端口
# ============================================================
FROM node:16-alpine

LABEL maintainer="SonicCoveradio"
LABEL description="SonicCoveradio NeteaseCloudMusicApi proxy with multi-user Redis session"

WORKDIR /app

# 复制依赖清单，单独安装（利用 Docker 层缓存）
COPY package.json package-lock.json* ./
RUN npm install --production --no-audit --no-fund

# 复制业务源码
COPY . .

ENV NODE_ENV=production
ENV PORT=7000
EXPOSE 7000

# 健康检查
HEALTHCHECK --interval=30s --timeout=5s --start-period=10s --retries=3 \
    CMD node -e "fetch('http://127.0.0.1:'+(process.env.PORT||7000)+'/health').then(r=>process.exit(r.ok?0:1)).catch(()=>process.exit(1))"

CMD ["node", "app.js"]
