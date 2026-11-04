# SonicCoveradio 编码风格

## 概述

本文档定义了 SonicCoveradio 的编码风格和命名规范，涵盖 Java、C++、JavaScript/TypeScript 和 CSS。

---

## Java 编码规范

### 命名规范

#### 类名

- **规则**：PascalCase
- **示例**：`MusicService`, `AuthController`, `MinIoFacade`
- **接口**：前缀 `I`
  - **示例**：`IMusicService`, `IFacade`

#### 文件名

- **规则**：与类名一致，PascalCase
- **示例**：`MusicService.java`, `AuthController.java`

#### 包名

- **规则**：小写，点分隔
- **示例**：`com.soniccoveradio.controller`, `com.soniccoveradio.service`

#### 成员变量

- **规则**：camelCase
- **示例**：`userName`, `musicId`, `playState`
- **静态变量**：`s_` 前缀 + camelCase
  - **示例**：`s_instance`, `s_logger`

#### 方法名

- **规则**：camelCase
- **示例**：`getMusicById()`, `handleRequest()`, `setPlayState()`
- **Getters**：`getXxx()` 或 `xxx()`
- **Setters**：`setXxx()`
- **布尔值**：`isXxx()`, `hasXxx()`, `canXxx()`

#### 常量

- **规则**：UPPER_CASE_SNAKE_CASE
- **示例**：`MAX_RETRY_COUNT`, `DEFAULT_TIMEOUT`

### 代码格式

#### 缩进

- **空格**：4

#### 花括号

- **位置**：K&R 风格（左花括号在同一行）

```java
public void function() {
    if (condition) {
        // code
    }
}
```

#### 行长度

- **最大**：120 字符

#### 空白

- **运算符周围**：`a + b`，不是 `a+b`
- **逗号后**：`func(a, b)`，不是 `func(a,b)`
- **括号内**：`if (x)`，不是 `if(x)`

### 类结构

```java
package com.soniccoveradio.service;

import org.springframework.stereotype.Service;

@Service
public class MusicServiceImpl implements MusicService {

    private final MusicMapper musicMapper;
    private final MinIoFacade minIoFacade;

    public MusicServiceImpl(MusicMapper musicMapper, MinIoFacade minIoFacade) {
        this.musicMapper = musicMapper;
        this.minIoFacade = minIoFacade;
    }

    @Override
    public Result<MusicDetailVO> getMusicById(String id) {
        // implementation
    }

    @Override
    public Result<PlayUrlVO> getPlayUrl(String musicId) {
        // implementation
    }
}
```

### 注解顺序

```java
@RestController
@RequestMapping("/web/music")
@RequiredArgsConstructor
public class MusicController { ... }
```

### 错误处理

- 使用 `BizException` 而非 `throw new RuntimeException()`
- 使用 `Result.fail()` 返回错误

---

## C++ 编码规范

### 命名规范

#### 类名

- **规则**：PascalCase
- **示例**：`PlayerController`, `AudioEngine`, `SCVinylWidget`
- **接口**：前缀 `I`
  - **示例**：`INetworkClient`, `IGlassEffect`

#### 文件名

- **规则**：snake_case
- **示例**：`player_controller.h`, `audio_engine.cpp`, `sc_vinyl_widget.h`

#### 命名空间

- **根**：无（Qt 项目通常不使用命名空间）
- **工具**：`utils::json`, `utils::file`

#### 成员变量

- **规则**：`m_` 前缀 + camelCase
- **示例**：`m_title`, `m_manager`, `m_networkClient`

#### 静态变量

- **规则**：`s_` 前缀 + camelCase
- **示例**：`s_instance`, `s_logger`

#### 函数名

- **规则**：camelCase
- **示例**：`loadConfig()`, `handleResponse()`, `setTheme()`
- **Getters**：`getXxx()` 或 `xxx()`
- **Setters**：`setXxx()`
- **布尔值**：`isXxx()`, `hasXxx()`, `canXxx()`

#### 常量

- **规则**：UPPER_CASE_SNAKE_CASE
- **示例**：`MAX_RETRY_COUNT`, `DEFAULT_TIMEOUT`

#### 枚举

- **规则**：PascalCase
- **成员**：PascalCase

```cpp
enum class ColorRole {
    Primary,
    Secondary,
    Success
};
```

### 代码格式

#### 缩进

- **空格**：4

#### 花括号

- **位置**：K&R 风格

#### 行长度

- **最大**：120 字符

### 头文件结构

```cpp
#ifndef SONIC_COVERADIO_PLAYER_CONTROLLER_H
#define SONIC_COVERADIO_PLAYER_CONTROLLER_H

#include <QObject>

class AudioEngine;
class ThemeManager;

class PlayerController : public QObject {
    Q_OBJECT
public:
    explicit PlayerController(QObject* parent = nullptr);
    ~PlayerController() override;

    void play(const QString& musicId);
    void pause();
    void stop();

signals:
    void playStateChanged(int state);

private:
    AudioEngine* m_audioEngine;
    ThemeManager* m_themeManager;
};

#endif // SONIC_COVERADIO_PLAYER_CONTROLLER_H
```

### Qt 特定规范

#### Q_OBJECT 宏

- **必需**：使用信号/槽的类
- **位置**：`class` 声明后，第一个成员前

#### Signals

- **规则**：camelCase，无返回类型

```cpp
signals:
    void clicked();
    void textChanged(const QString& text);
```

#### Slots

- **规则**：camelCase

```cpp
slots:
    void onButtonClicked();
    void updateText(const QString& text);
```

#### Properties

- **规则**：使用 Q_PROPERTY 宏进行内省

```cpp
Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)
```

### C++17 特性

#### 必需特性

| 特性 | 用途 |
|------|------|
| `std::unique_ptr` | 所有权管理 |
| `std::shared_ptr` | 共享所有权 |
| `std::optional` | 可选值 |
| `constexpr` | 编译时常量 |
| `inline` | 头文件内函数 |

#### 禁止特性

- **裸指针**：使用智能指针替代
- **裸数组**：使用 `std::vector` 替代
- **`new`/`delete`**：使用智能指针替代

---

## JavaScript/TypeScript 编码规范

### 命名规范

#### 类名

- **规则**：PascalCase
- **示例**：`PlayerStore`, `MusicApi`

#### 文件名

- **规则**：kebab-case
- **示例**：`player-store.js`, `music-api.js`

#### 变量名

- **规则**：camelCase
- **示例**：`userName`, `musicList`, `currentIndex`

#### 常量

- **规则**：UPPER_CASE_SNAKE_CASE
- **示例**：`MAX_RETRY`, `API_BASE_URL`

#### 函数名

- **规则**：camelCase
- **示例**：`getMusic()`, `handlePlay()`

#### 组件名

- **规则**：PascalCase
- **示例**：`PlayerBar`, `SongRow`

### 代码格式

#### 缩进

- **空格**：2

#### 花括号

- **位置**：同一行

```javascript
function playMusic(id) {
    if (id) {
        // code
    }
}
```

#### 分号

- **必需**：每条语句末尾

### Vue 组件结构

```vue
<template>
  <div class="player-bar">
    <!-- template content -->
  </div>
</template>

<script setup>
import { ref, computed } from 'vue'

// imports

// reactive state
const currentMusic = ref(null)
const isPlaying = ref(false)

// computed properties
const progress = computed(() => {
    // calculation
})

// methods
function play() {
    // implementation
}

// lifecycle hooks
onMounted(() => {
    // initialization
})
</script>

<style scoped>
.player-bar {
    /* styles */
}
</style>
```

### 导入顺序

1. Vue 核心模块
2. 第三方库
3. 项目内部模块
4. 样式文件

```javascript
import { ref, computed } from 'vue'
import axios from 'axios'
import { usePlayerStore } from '@/store/player'
import '@/assets/style/main.scss'
```

---

## CSS 编码规范

### 命名规范

#### 类名

- **规则**：kebab-case
- **示例**：`.player-bar`, `.glass-effect`, `.song-row`

#### CSS 变量

- **规则**：`--` 前缀 + kebab-case
- **示例**：`--color-primary`, `--spacing-md`, `--radius-lg`

### 代码格式

#### 缩进

- **空格**：2

#### 属性顺序

1. 定位属性（position, top, left, right, bottom, z-index）
2. 盒模型（display, flex, grid, width, height, margin, padding, border）
3. 背景（background）
4. 文本（color, font, text-align）
5. 动画（transition, animation）

```css
.element {
    position: absolute;
    top: 0;
    left: 0;
    display: flex;
    width: 100%;
    height: 50px;
    margin: 0;
    padding: 8px;
    background: rgba(255, 255, 255, 0.65);
    color: #1c1c1e;
    font-size: 14px;
    transition: all 0.2s ease;
}
```

### 注释

```css
/* 组件：播放控制栏 */
.player-bar {
    /* 定位：固定在底部 */
    position: fixed;
    bottom: 0;
}
```

---

## 通用规范

### 注释

#### 单行注释

```java
// 获取音乐详情
MusicEntity music = musicMapper.selectById(id);
```

```cpp
// 获取音乐详情
MusicEntity music = musicMapper->selectById(id);
```

```javascript
// 获取音乐详情
const music = await getMusic(id)
```

#### 多行注释

```java
/**
 * 获取音乐播放链接
 * 
 * @param musicId 音乐 ID
 * @return 播放链接信息
 */
Result<PlayUrlVO> getPlayUrl(String musicId);
```

### 日志

#### Java

```java
import lombok.extern.slf4j.Slf4j;

@Slf4j
public class MusicService {
    public void play(String musicId) {
        log.info("开始播放音乐: {}", musicId);
        try {
            // code
        } catch (Exception e) {
            log.error("播放音乐失败: {}", musicId, e);
        }
    }
}
```

#### C++

```cpp
#include "utils/Logger.hpp"

void play(const QString& musicId) {
    SC_INFO("开始播放音乐: {}", musicId);
    try {
        // code
    } catch (const std::exception& e) {
        SC_ERROR("播放音乐失败: {}, {}", musicId, e.what());
    }
}
```

### 错误处理

#### Java

```java
public Result<User> login(LoginDTO dto) {
    UserEntity user = userMapper.selectByUsername(dto.getUsername());
    if (user == null) {
        return Result.fail(1001, "用户不存在");
    }
    if (!BCrypt.checkpw(dto.getPassword(), user.getPassword())) {
        return Result.fail(1002, "密码错误");
    }
    // success
}
```

#### C++

```cpp
Result<User> login(const LoginDTO& dto) {
    UserEntity* user = userMapper->selectByUsername(dto.username);
    if (!user) {
        return Err(Error(ErrorCode::NotFound, "用户不存在"));
    }
    if (!BCrypt::checkpw(dto.password, user->password)) {
        return Err(Error(ErrorCode::Unauthorized, "密码错误"));
    }
    // success
}
```

---

## 代码审查清单

### Java

- ☑ 类名使用 PascalCase
- ☑ 方法名使用 camelCase
- ☑ 常量使用 UPPER_CASE_SNAKE_CASE
- ☑ 构造函数注入依赖
- ☑ 使用 `@Override` 注解
- ☑ 使用 Lombok 简化代码
- ☑ 使用 `BizException` 处理业务错误
- ☑ 日志使用 SLF4J
- ☑ 使用 `Result<T>` 返回值

### C++

- ☑ 类名使用 PascalCase
- ☑ 文件名使用 snake_case
- ☑ 成员变量使用 `m_` 前缀
- ☑ 使用智能指针
- ☑ 使用 `override` 关键字
- ☑ 使用 `Q_OBJECT` 宏
- ☑ 使用 `Result<T>` 进行错误处理
- ☑ 头文件保护存在
- ☑ 使用 Doxygen 注释

### JavaScript/TypeScript

- ☑ 变量名使用 camelCase
- ☑ 组件名使用 PascalCase
- ☑ 文件名使用 kebab-case
- ☑ 使用 `const`/`let` 而非 `var`
- ☑ Vue 组件使用 `<script setup>`
- ☑ 使用 Composition API
- ☑ 导入顺序正确
- ☑ 使用 `.env` 管理环境变量

### CSS

- ☑ 类名使用 kebab-case
- ☑ CSS 变量使用 `--` 前缀
- ☑ 属性顺序规范
- ☑ 使用 scoped 样式
- ☑ 使用 CSS 自定义属性（变量）
- ☑ 使用 `clamp()` 实现响应式