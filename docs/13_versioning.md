# SonicCoveradio 版本策略

## 概述

本文档定义了 SonicCoveradio 的版本策略，基于语义化版本（SemVer）2.0，涵盖后端、Qt 客户端和前端 Vue 的版本管理。

---

## 语义化版本

### 格式

```
MAJOR.MINOR.PATCH
```

### MAJOR 版本

- **递增**: 破坏性 API 变更
- **兼容性**: 不向后兼容
- **示例**:
  - 删除公共 API
  - 更改方法签名
  - 重命名类或函数
  - 删除枚举值

### MINOR 版本

- **递增**: 新功能，向后兼容
- **兼容性**: 完全向后兼容
- **示例**:
  - 添加新的公共类
  - 向现有类添加新方法
  - 添加新的枚举值
  - 添加带默认值的新参数
  - 弃用（但不删除）现有 API

### PATCH 版本

- **递增**: 仅 Bug 修复
- **兼容性**: 完全向后兼容
- **示例**:
  - 修复 Bug
  - 改进性能
  - 修复文档

---

## API 稳定性

### 公共 API

**定义**: Controller 层暴露的 RESTful API 接口。

**保证**: 公共 API 在 **次要版本** 间保持兼容。

**示例**:
```
1.0 → 1.1 → 1.2: 向后兼容
1.2 → 2.0: 允许破坏性变更
```

### API 版本控制

```
/api/v1/music/{id}      # v1 版本
/api/v2/music/{id}      # v2 版本（可能包含破坏性变更）
```

---

## 版本查询 API

### 运行时版本检查

```java
@GetMapping("/api/v1/version")
public Result<VersionInfo> getVersion() {
    return Result.ok(new VersionInfo(
        "1.0.0",
        "2026-07-01",
        "SonicCoveradio Backend"
    ));
}
```

### Qt 版本检查

```cpp
class VersionInfo {
public:
    static QString appVersion();        // "1.0.0"
    static QString buildDate();         // "2026-07-01"
    static QString gitCommit();         // "a1b2c3d"
};
```

---

## 发布流程

### 发布前检查清单

- [ ] 所有测试通过
- [ ] 文档已更新
- [ ] API 兼容性已验证
- [ ] `pom.xml` / `CMakeLists.txt` / `package.json` 中的版本号已更新
- [ ] Changelog 已更新

### 发布分支

```bash
git checkout -b release/1.0.0
```

### 打标签

```bash
git tag -a v1.0.0 -m "Version 1.0.0"
git push origin v1.0.0
```

### Changelog

每个发布必须有 changelog 条目：

```markdown
## 1.0.0 (2026-07-01)

### Added
- 初始发布
- 后端 SpringBoot 服务
- Qt 桌面客户端
- Vue Web 前端
- RedisSearch 全文搜索
- MinIO 对象存储
- 网易云音乐代理

### Fixed
- 无

### Deprecated
- 无
```

---

## 弃用策略

### 标记弃用

- 使用 `@Deprecated` 注解（Java）
- 使用 `[[deprecated]]` 属性（C++）
- 添加文档说明
- 提供迁移指南

**Java 示例**:
```java
/**
 * @deprecated 使用 newMethod() 代替
 */
@Deprecated
public void oldMethod() {
    // ...
}
```

**C++ 示例**:
```cpp
[[deprecated("Use newMethod() instead")]]
void oldMethod();
```

### 删除

- 弃用的 API 必须保留至少一个主要版本
- 删除必须在发布说明中宣布
- 必须提供迁移指南

---

## 兼容性矩阵

| 版本 | SpringBoot | Qt | Vue |
|------|-----------|-----|-----|
| 1.0.x | 2.7.6 | 6.5+ | 3.x |
| 1.1.x | 2.7.6 | 6.5+ | 3.x |
| 2.0.x | 3.x | 6.6+ | 3.x |

---

## 版本审查检查清单

- ☑ 版本遵循 SemVer 格式
- ☑ MAJOR 版本在破坏性变更时递增
- ☑ MINOR 版本在添加新功能时递增
- ☑ PATCH 版本在 Bug 修复时递增
- ☑ 公共 API 在次要版本间保持兼容
- ☑ API 版本控制正确（/api/v1/）
- ☑ 版本 API 是最新的
- ☑ Changelog 已更新
- ☑ 弃用的 API 已正确标记
- ☑ 遵循发布流程