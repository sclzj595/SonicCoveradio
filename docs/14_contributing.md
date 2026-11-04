# SonicCoveradio 贡献指南

## 概述

本文档定义了 SonicCoveradio 的贡献工作流和标准，包括代码贡献、问题报告和文档改进。

---

## 行为准则

### 尊重

- 尊重所有贡献者
- 倾听不同意见
- 提供建设性反馈

### 质量

- 保持高代码质量
- 遵循现有模式
- 为新代码编写测试

### 透明

- 记录你的变更
- 解释你的推理
- 遵循审查流程

---

## 开始贡献

### 前置条件

- **后端**: JDK 8+, Maven, MySQL, Redis
- **Qt**: Qt 6.5+, CMake 3.24+, C++17 编译器
- **前端**: Node.js 18+, npm/yarn
- **通用**: Git, Docker

### Fork 仓库

```bash
git clone https://github.com/yourusername/SonicCoveradio.git
cd SonicCoveradio
```

### 构建项目

```bash
# 后端
cd backend-springboot
mvn compile

# Qt
cd client-qt-desktop
mkdir build && cd build
cmake ..
cmake --build .

# 前端
cd client-vue-web
npm install
npm run dev
```

---

## 贡献工作流

### 1. 查找问题

- 查看标记为 "good first issue" 的问题
- 查看标记为 "help wanted" 的问题
- 在问题中讨论你的计划

### 2. 创建分支

```bash
git checkout -b feature/your-feature-name
```

**分支命名规范**:
- `feature/` - 新功能
- `fix/` - Bug 修复
- `refactor/` - 重构
- `docs/` - 文档
- `test/` - 测试

### 3. 进行更改

- 遵循编码风格指南
- 编写测试
- 更新文档

### 4. 提交

#### 提交消息格式

```
<type>(<scope>): <description>

<可选正文>

<可选页脚>
```

#### 类型

| 类型 | 描述 |
|------|------|
| `feat` | 新功能 |
| `fix` | Bug 修复 |
| `docs` | 文档变更 |
| `style` | 代码风格变更 |
| `refactor` | 重构 |
| `test` | 测试变更 |
| `chore` | 构建/CI 变更 |

#### 示例

```
feat(music): 添加歌曲播放链接获取接口

- 实现 MusicService.getPlayUrl() 方法
- 添加 Redis 缓存，TTL 5 分钟
- 更新 MusicController 添加 /api/v1/music/{id}/playurl 接口
- 添加单元测试

Closes #123
```

### 5. 推送

```bash
git push origin feature/your-feature-name
```

### 6. 创建 Pull Request

- 标题: 与提交消息相同
- 描述: 解释变更内容
- 引用相关问题
- 请求维护者审查

### 7. 审查流程

- 处理审查评论
- 必要时更新测试
- 等待批准

### 8. 合并

- Squash and merge
- 删除分支

---

## 代码审查指南

### 审查者

- 检查代码质量
- 验证测试覆盖率
- 确保 API 兼容性
- 遵循设计原则

### 贡献者

- 响应评论
- 做出请求的更改
- 必要时重新基址

---

## 测试

### 运行测试

```bash
# 后端
cd backend-springboot
mvn test

# Qt
cd client-qt-desktop/build
ctest -v

# 前端
cd client-vue-web
npm test
```

### 测试要求

- 新代码必须有单元测试
- 测试必须在所有平台通过
- 覆盖率必须达到目标

---

## 文档

### 更新文档

- 更新相关文档文件
- 添加使用示例
- 更新 changelog

---

## 许可证

### 许可证

SonicCoveradio 使用 MIT 许可证。

### 贡献者许可协议

通过贡献，你同意你的贡献将使用相同的许可证。

---

## 问题

- 创建 issue 提问
- 参与讨论
- 向维护者寻求帮助

---

## 贡献审查清单

- ☑ 分支遵循命名约定
- ☑ 提交消息遵循格式
- ☑ 代码遵循编码风格
- ☑ 添加/更新了测试
- ☑ 更新了文档
- ☑ 更新了 Changelog
- ☑ 所有测试通过
- ☑ API 兼容性已验证
- ☑ Pull request 描述清晰
- ☑ 审查评论已处理