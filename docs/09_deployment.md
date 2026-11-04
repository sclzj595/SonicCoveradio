# SonicCoveradio 部署指南

## 概述

本文档定义了 SonicCoveradio 的部署方案，包括开发环境、生产环境的部署流程、配置说明和运维建议。

---

## 技术栈

| 组件 | 版本 | 用途 |
|------|------|------|
| MySQL | 8.0 | 业务数据库 |
| Redis | 6.4 + RediSearch 2.8.12 | 缓存 + 全文搜索 |
| MinIO | latest | 对象存储 |
| Node.js | 18+ | 网易云代理中间层 |
| SpringBoot | 2.7.6 | 后端服务 |
| Nginx | latest | 反向代理 |

---

## 开发环境部署

### 前提条件

- Docker 20.10+
- Docker Compose 2.0+

### 一键启动

```bash
cd deploy
docker-compose up -d
```

### 服务端口

| 服务 | 端口 | 说明 |
|------|------|------|
| MySQL | 3306 | 业务数据库 |
| Redis | 6379 | 缓存和搜索 |
| MinIO | 9000/9001 | 对象存储/控制台 |
| Netease Proxy | 7000 | 网易云代理 |
| SpringBoot | 8080 | 后端 API |

### 环境变量

```bash
# MySQL
MYSQL_ROOT_PASSWORD: root123
MYSQL_DATABASE: vibemusic
MYSQL_USER: vibemusic
MYSQL_PASSWORD: vibemusic123

# Redis
REDIS_PASSWORD: redis123

# MinIO
MINIO_ROOT_USER: vibemusic
MINIO_ROOT_PASSWORD: vibemusic123

# Netease Proxy
NODE_ENV: production
PORT: 7000
REDIS_HOST: redis
REDIS_PORT: 6379
REDIS_PASSWORD: redis123
NETEASE_COOKIE_ENC_KEY: change-me-in-prod-32bytes
RATE_LIMIT_IP_PER_MIN: 120
RATE_LIMIT_USER_PER_MIN: 90
COOKIE_TTL_SECONDS: 604800

# SpringBoot
SPRING_PROFILES_ACTIVE: prod
SPRING_DATASOURCE_URL: jdbc:mysql://mysql:3306/vibemusic?useUnicode=true&characterEncoding=utf8&serverTimezone=Asia/Shanghai
SPRING_DATASOURCE_USERNAME: vibemusic
SPRING_DATASOURCE_PASSWORD: vibemusic123
SPRING_REDIS_HOST: redis
SPRING_REDIS_PORT: 6379
SPRING_REDIS_PASSWORD: redis123
NETEASE_PROXY_BASE_URL: http://node-netease-proxy:7000
```

---

## 生产环境部署

### Docker Compose 配置

```yaml
version: '3.8'

networks:
  soniccoveradio-net:
    driver: bridge

volumes:
  mysql-data:
  redis-data:
  minio-data:

services:
  mysql:
    image: mysql:8.0
    container_name: soniccoveradio-mysql
    restart: unless-stopped
    environment:
      MYSQL_ROOT_PASSWORD: ${MYSQL_ROOT_PASSWORD}
      MYSQL_DATABASE: vibemusic
      MYSQL_USER: ${MYSQL_USER}
      MYSQL_PASSWORD: ${MYSQL_PASSWORD}
      TZ: Asia/Shanghai
    ports:
      - "3306:3306"
    volumes:
      - mysql-data:/var/lib/mysql
      - ../sql:/docker-entrypoint-initdb.d:ro
    networks: [soniccoveradio-net]

  redis:
    image: redislabs/redisearch:2.8.12
    container_name: soniccoveradio-redis
    restart: unless-stopped
    command: >
      redis-server
      --requirepass ${REDIS_PASSWORD}
      --save 60 1
      --appendonly yes
    ports:
      - "6379:6379"
    volumes:
      - redis-data:/data
    networks: [soniccoveradio-net]

  minio:
    image: minio/minio:latest
    container_name: soniccoveradio-minio
    restart: unless-stopped
    command: server /data --console-address ":9001"
    environment:
      MINIO_ROOT_USER: ${MINIO_ROOT_USER}
      MINIO_ROOT_PASSWORD: ${MINIO_ROOT_PASSWORD}
    ports:
      - "9000:9000"
      - "9001:9001"
    volumes:
      - minio-data:/data
    networks: [soniccoveradio-net]

  node-netease-proxy:
    build:
      context: ../NeteaseCloudMusicApi
      dockerfile: Dockerfile
    container_name: soniccoveradio-netease-proxy
    restart: unless-stopped
    environment:
      NODE_ENV: production
      PORT: 7000
      REDIS_HOST: redis
      REDIS_PORT: 6379
      REDIS_PASSWORD: ${REDIS_PASSWORD}
      NETEASE_COOKIE_ENC_KEY: ${NETEASE_COOKIE_ENC_KEY}
      RATE_LIMIT_IP_PER_MIN: 120
      RATE_LIMIT_USER_PER_MIN: 90
      COOKIE_TTL_SECONDS: 604800
    ports:
      - "7000:7000"
    depends_on: [redis]
    networks: [soniccoveradio-net]

  backend-springboot:
    build:
      context: ../backend-springboot/demo
      dockerfile: Dockerfile
    container_name: soniccoveradio-backend
    restart: unless-stopped
    environment:
      SPRING_PROFILES_ACTIVE: prod
      SPRING_DATASOURCE_URL: jdbc:mysql://mysql:3306/vibemusic?useUnicode=true&characterEncoding=utf8&serverTimezone=Asia/Shanghai
      SPRING_DATASOURCE_USERNAME: ${MYSQL_USER}
      SPRING_DATASOURCE_PASSWORD: ${MYSQL_PASSWORD}
      SPRING_REDIS_HOST: redis
      SPRING_REDIS_PORT: 6379
      SPRING_REDIS_PASSWORD: ${REDIS_PASSWORD}
      NETEASE_PROXY_BASE_URL: http://node-netease-proxy:7000
    ports:
      - "8080:8080"
    depends_on: [mysql, redis, node-netease-proxy]
    networks: [soniccoveradio-net]
```

### .env 文件示例

```env
MYSQL_ROOT_PASSWORD=your-strong-root-password
MYSQL_USER=soniccoveradio
MYSQL_PASSWORD=your-strong-mysql-password
REDIS_PASSWORD=your-strong-redis-password
MINIO_ROOT_USER=soniccoveradio
MINIO_ROOT_PASSWORD=your-strong-minio-password
NETEASE_COOKIE_ENC_KEY=your-32-byte-encryption-key
```

---

## Nginx 配置

### 反向代理

```nginx
server {
    listen 80;
    server_name your-domain.com;

    location / {
        proxy_pass http://localhost:8080;
        proxy_set_header Host $host;
        proxy_set_header X-Real-IP $remote_addr;
        proxy_set_header X-Forwarded-For $proxy_add_x_forwarded_for;
        proxy_set_header X-Forwarded-Proto $scheme;
        
        proxy_connect_timeout 10s;
        proxy_read_timeout 30s;
        proxy_send_timeout 30s;
    }

    location /api/ {
        proxy_pass http://localhost:8080/api/;
        proxy_set_header Host $host;
        proxy_set_header X-Real-IP $remote_addr;
        proxy_set_header X-Forwarded-For $proxy_add_x_forwarded_for;
        proxy_set_header X-Forwarded-Proto $scheme;
    }

    location /static/ {
        root /path/to/frontend/dist;
        expires 30d;
    }

    error_page 500 502 503 504 /50x.html;
    location = /50x.html {
        root /usr/share/nginx/html;
    }
}
```

---

## SSL/TLS 配置

### Let's Encrypt

```bash
# 安装 Certbot
sudo apt install certbot python3-certbot-nginx

# 生成证书
sudo certbot --nginx -d your-domain.com -d www.your-domain.com

# 自动续期
sudo certbot renew --dry-run
```

### Nginx SSL 配置

```nginx
server {
    listen 443 ssl http2;
    server_name your-domain.com;

    ssl_certificate /etc/letsencrypt/live/your-domain.com/fullchain.pem;
    ssl_certificate_key /etc/letsencrypt/live/your-domain.com/privkey.pem;
    ssl_protocols TLSv1.2 TLSv1.3;
    ssl_ciphers HIGH:!aNULL:!MD5;
    ssl_prefer_server_ciphers on;

    location / {
        proxy_pass http://localhost:8080;
        proxy_set_header Host $host;
        proxy_set_header X-Real-IP $remote_addr;
        proxy_set_header X-Forwarded-For $proxy_add_x_forwarded_for;
        proxy_set_header X-Forwarded-Proto $scheme;
    }
}

server {
    listen 80;
    server_name your-domain.com;
    return 301 https://$server_name$request_uri;
}
```

---

## 数据库初始化

### SQL 脚本

```bash
# 初始化数据库
docker exec -i soniccoveradio-mysql mysql -uroot -p vibemusic < sql/init.sql

# 导入初始数据
docker exec -i soniccoveradio-mysql mysql -uroot -p vibemusic < sql/data.sql
```

---

## 运维指南

### 日志管理

```bash
# 查看所有容器日志
docker-compose logs -f

# 查看特定容器日志
docker-compose logs -f backend-springboot

# 查看 MySQL 慢查询日志
docker exec soniccoveradio-mysql tail -f /var/log/mysql/slow.log
```

### 备份策略

```bash
# MySQL 备份
docker exec soniccoveradio-mysql mysqldump -uroot -p vibemusic > backup_$(date +%Y%m%d).sql

# Redis 备份
docker exec soniccoveradio-redis redis-cli -a redis123 SAVE

# MinIO 备份
tar -czf minio_backup_$(date +%Y%m%d).tar.gz /var/lib/docker/volumes/deploy_minio-data/_data
```

### 健康检查

```bash
# 检查服务状态
curl http://localhost:8080/api/health

# 检查 MySQL
docker exec soniccoveradio-mysql mysqladmin -uroot -p ping

# 检查 Redis
docker exec soniccoveradio-redis redis-cli -a redis123 PING

# 检查 MinIO
curl http://localhost:9000/minio/health/live
```

---

## 部署审查清单

- ☑ Docker Compose 配置正确
- ☑ 环境变量已配置（生产环境使用 .env）
- ☑ 数据库密码足够安全
- ☑ Redis 启用了密码认证
- ☑ MinIO 控制台端口不对外暴露（生产环境）
- ☑ Nginx 配置了反向代理和超时
- ☑ SSL/TLS 证书已配置
- ☑ 数据库初始化脚本已执行
- ☑ 备份策略已制定
- ☑ 健康检查端点已配置