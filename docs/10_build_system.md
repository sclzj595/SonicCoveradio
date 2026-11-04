# SonicCoveradio 构建系统规范

## 概述

本文档定义了 SonicCoveradio 的构建系统配置，包括后端 SpringBoot 的 Maven 构建、Qt 客户端的 CMake 构建以及前端 Vue 的构建配置。

---

## 后端构建（Maven）

### 项目结构

```
backend-springboot/
├── pom.xml                    # Maven 配置
└── src/
    └── main/
        ├── java/
        │   └── com/soniccoveradio/
        └── resources/
            ├── application.yml
            └── schema.sql
```

### Maven 依赖

| 依赖 | 版本 | 用途 |
|------|------|------|
| spring-boot-starter-web | 2.7.6 | Web 框架 |
| spring-boot-starter-security | 2.7.6 | 安全框架 |
| spring-boot-starter-data-redis | 2.7.6 | Redis 支持 |
| spring-boot-starter-validation | 2.7.6 | 参数校验 |
| mybatis-plus-boot-starter | 3.5.5 | ORM 框架 |
| mysql-connector-j | 8.0.33 | MySQL 驱动 |
| jjwt-api/jjwt-impl/jjwt-jackson | 0.11.5 | JWT 鉴权 |
| okhttp | 4.12.0 | HTTP 客户端 |
| minio | 8.5.10 | 对象存储 |
| zxing-core/zxing-javase | 3.5.3 | 二维码生成 |
| lombok | - | 代码简化 |
| fastjson2 | 2.0.51 | JSON 处理 |
| commons-lang3 | - | 工具库 |

### 构建命令

```bash
# 编译
cd backend-springboot
mvn compile

# 打包
mvn package

# 跳过测试打包
mvn package -DskipTests

# 运行
mvn spring-boot:run

# 运行指定 profile
mvn spring-boot:run -Dspring.profiles.active=prod
```

### Docker 构建

```dockerfile
FROM openjdk:8-jdk-alpine
VOLUME /tmp
COPY target/soniccoveradio-backend-0.0.1-SNAPSHOT.jar app.jar
ENTRYPOINT ["java","-jar","/app.jar"]
```

---

## Qt 客户端构建（CMake）

### CMake 要求

- **最低版本**: 3.24
- **C++ 标准**: 17
- **Qt 版本**: 6.5+

### 项目结构

```
client-qt-desktop/
├── CMakeLists.txt              # 根目录 CMakeLists.txt
├── src/
│   ├── main.cpp
│   ├── domain/                 # 领域层
│   ├── application/            # 应用层
│   ├── repository/             # 仓储层
│   ├── core/                   # 核心层
│   ├── service/                # 服务层
│   └── ui/                     # UI 层
└── res/
    ├── resources.qrc
    └── theme/
```

### Qt 模块依赖

| 模块 | 用途 |
|------|------|
| Qt6::Widgets | UI 组件 |
| Qt6::Network | 网络请求 |
| Qt6::Multimedia | 音频播放 |
| Qt6::Core | 核心功能 |
| Qt6::Sql | 本地数据库 |
| Qt6::Concurrent | 并发处理 |

### 构建命令

```bash
# 创建构建目录
mkdir build && cd build

# 配置
cmake ..

# 构建
cmake --build .

# Debug 构建
cmake .. -DCMAKE_BUILD_TYPE=Debug
cmake --build .

# Release 构建
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build .
```

### 构建选项

| 选项 | 描述 | 默认值 |
|------|------|--------|
| `CMAKE_BUILD_TYPE` | 构建类型 (Debug/Release/RelWithDebInfo) | Debug |
| `BUILD_SHARED_LIBS` | 构建共享库 | OFF |

### Windows 部署

```cmake
if(WIN32)
    set_target_properties(${PROJECT_NAME} PROPERTIES WIN32_EXECUTABLE TRUE)
    target_link_libraries(${PROJECT_NAME} PRIVATE dwmapi)

    set(DEPLOY_DIR "$<TARGET_FILE_DIR:${PROJECT_NAME}>")
    set(WIN_DEPLOY "${QT6_INSTALL_PREFIX}/bin/windeployqt.exe")
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND "${WIN_DEPLOY}" "$<TARGET_FILE:${PROJECT_NAME}>"
                --dir "${DEPLOY_DIR}"
                --release
                --qmldir "${CMAKE_SOURCE_DIR}/src"
                --no-translations
                --no-system-d3d-compiler
                --no-virtualkeyboard
                --no-opengl-sw
        COMMENT "Deploying Qt6 runtime (windeployqt)..."
    )
endif()
```

---

## 前端构建（Vue）

### 项目结构

```
client-vue-web/
├── package.json
├── vite.config.js
├── src/
│   ├── main.js
│   ├── App.vue
│   ├── components/
│   ├── views/
│   └── assets/
└── dist/
```

### 构建命令

```bash
# 安装依赖
npm install

# 开发模式
npm run dev

# 生产构建
npm run build

# 预览构建结果
npm run preview
```

### Vite 配置

```javascript
import { defineConfig } from 'vite'
import vue from '@vitejs/plugin-vue'

export default defineConfig({
  plugins: [vue()],
  server: {
    port: 3000,
    proxy: {
      '/api': {
        target: 'http://localhost:8080',
        changeOrigin: true
      }
    }
  },
  build: {
    outDir: 'dist',
    sourcemap: false
  }
})
```

---

## Docker Compose 构建

### 一键构建启动

```bash
cd deploy
docker-compose up -d --build
```

### 构建指定服务

```bash
# 只构建后端
docker-compose build backend-springboot

# 只构建网易云代理
docker-compose build node-netease-proxy
```

---

## 构建系统审查清单

### 后端 Maven
- ☑ pom.xml 版本管理正确
- ☑ SpringBoot 版本统一管理
- ☑ 依赖版本兼容
- ☑ 打包配置正确
- ☑ Dockerfile 配置正确

### Qt CMake
- ☑ CMakeLists.txt 遵循标准结构
- ☑ Qt6 依赖正确指定
- ☑ 源文件分组清晰
- ☑ Windows 部署配置正确
- ☑ 构建类型支持 Debug/Release

### 前端 Vue
- ☑ package.json 脚本完整
- ☑ Vite 配置正确
- ☑ 代理配置正确
- ☑ 构建输出目录正确

### Docker Compose
- ☑ 所有服务配置正确
- ☑ 依赖关系正确 (depends_on)
- ☑ 网络配置正确
- ☑ 数据卷配置正确
- ☑ 环境变量配置正确