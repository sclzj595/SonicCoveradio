# SonicCoveradio 测试规范

## 概述

本文档定义了 SonicCoveradio 的测试策略，包括测试类型、覆盖率要求和测试基础设施。

---

## 测试类型

### 单元测试

- **范围**: 单个类和函数
- **隔离**: 对依赖使用 mock
- **框架**: SpringBoot Test（后端）/ Qt Test（Qt）/ Jest（前端）
- **位置**: `backend-springboot/src/test/` / `client-qt-desktop/tests/` / `client-vue-web/tests/`

### 集成测试

- **范围**: 多个组件协同工作
- **示例**: Controller + Service + Repository 工作流
- **位置**: `backend-springboot/src/test/integration/`

### API 测试

- **范围**: RESTful API 接口
- **框架**: Postman / Newman / SpringBoot MockMvc
- **位置**: `backend-springboot/src/test/api/`

### UI 测试

- **范围**: UI 组件和交互
- **框架**: Qt Test（Qt）/ Cypress（前端）
- **位置**: `client-qt-desktop/tests/ui/` / `client-vue-web/tests/e2e/`

### 回归测试

- **范围**: Bug 修复和向后兼容性
- **触发**: 每个 PR 都运行
- **位置**: `backend-springboot/src/test/regression/`

---

## 测试覆盖率要求

| 模块 | 目标覆盖率 | 状态 |
|------|------------|------|
| **Controller** | >70% | 必需 |
| **Service** | >80% | 必需 |
| **Facade** | >80% | 必需 |
| **Mapper** | >60% | 必需 |
| **Domain (Qt)** | >70% | 必需 |
| **Core (Qt)** | >70% | 必需 |
| **UI Components (Vue)** | >60% | 必需 |

---

## 测试结构

### 后端测试结构

```
backend-springboot/src/test/
├── java/com/soniccoveradio/
│   ├── unit/              # 单元测试
│   │   ├── controller/
│   │   ├── service/
│   │   ├── facade/
│   │   └── mapper/
│   ├── integration/       # 集成测试
│   │   └── controller_service/
│   ├── api/               # API 测试
│   │   └── v1/
│   └── regression/        # 回归测试
│       └── issue_xxx/
└── resources/
    ├── application-test.yml
    └── schema.sql
```

### Qt 测试结构

```
client-qt-desktop/tests/
├── unit/
│   ├── domain/
│   ├── core/
│   └── ui/
├── integration/
│   └── playback/
└── ui/
    ├── button_test.cpp
    ├── vinyl_test.cpp
    └── player_test.cpp
```

### Vue 测试结构

```
client-vue-web/tests/
├── unit/
│   ├── components/
│   ├── views/
│   └── utils/
└── e2e/
    ├── home.spec.js
    ├── search.spec.js
    └── player.spec.js
```

---

## 测试框架

### SpringBoot Test

```java
@SpringBootTest
@AutoConfigureMockMvc
class MusicControllerTest {

    @Autowired
    private MockMvc mockMvc;

    @MockBean
    private MusicService musicService;

    @Test
    void testGetMusicById() throws Exception {
        MusicVO expected = new MusicVO();
        expected.setId(1L);
        expected.setName("测试歌曲");

        when(musicService.getMusicById("1")).thenReturn(expected);

        mockMvc.perform(get("/api/v1/music/1"))
                .andExpect(status().isOk())
                .andExpect(jsonPath("$.code").value(0))
                .andExpect(jsonPath("$.data.name").value("测试歌曲"));
    }
}
```

### Qt Test

```cpp
#include <QtTest/QtTest>
#include "src/domain/PlaybackStateMachine.h"

class PlaybackStateMachineTest : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void cleanupTestCase();
    
    void testInitialState();
    void testPlayPauseTransition();
    void testErrorRecovery();
};

void PlaybackStateMachineTest::testInitialState() {
    PlaybackStateMachine machine;
    QVERIFY(machine.currentState() == PlaybackStateMachine::State::Stopped);
}

void PlaybackStateMachineTest::testPlayPauseTransition() {
    PlaybackStateMachine machine;
    machine.play();
    QVERIFY(machine.currentState() == PlaybackStateMachine::State::Playing);
    
    machine.pause();
    QVERIFY(machine.currentState() == PlaybackStateMachine::State::Paused);
}

QTEST_APPLESS_MAIN(PlaybackStateMachineTest)
#include "playback_state_machine_test.moc"
```

### Vue Jest

```javascript
import { shallowMount } from '@vue/test-utils'
import SongRow from '@/components/SongRow.vue'

describe('SongRow', () => {
  const mockSong = {
    id: 1,
    name: '测试歌曲',
    artist: '测试歌手',
    album: '测试专辑',
    duration: 245000
  }

  it('renders song information correctly', () => {
    const wrapper = shallowMount(SongRow, {
      props: { song: mockSong }
    })
    
    expect(wrapper.find('.song-name').text()).toBe('测试歌曲')
    expect(wrapper.find('.song-artist').text()).toBe('测试歌手')
    expect(wrapper.find('.song-album').text()).toBe('测试专辑')
  })

  it('emits play event when play button is clicked', () => {
    const wrapper = shallowMount(SongRow, {
      props: { song: mockSong }
    })
    
    wrapper.find('.play-btn').trigger('click')
    expect(wrapper.emitted('play')).toBeTruthy()
    expect(wrapper.emitted('play')[0][0]).toEqual(mockSong)
  })
})
```

---

## 测试执行

### 后端测试

```bash
# 运行所有测试
cd backend-springboot
mvn test

# 运行指定测试
mvn test -Dtest=MusicControllerTest

# 生成覆盖率报告
mvn jacoco:report

# 查看覆盖率
open target/site/jacoco/index.html
```

### Qt 测试

```bash
# 构建测试
cd client-qt-desktop/build
cmake .. -DBUILD_TESTS=ON
cmake --build .

# 运行所有测试
ctest

# 运行特定测试
ctest -R PlaybackStateMachineTest

# 运行并显示详细输出
ctest -v
```

### Vue 测试

```bash
# 运行单元测试
cd client-vue-web
npm run test

# 运行 e2e 测试
npm run test:e2e

# 生成覆盖率报告
npm run test:coverage
```

---

## 测试指南

### 测试内容

- **正常路径**: 预期行为
- **边界情况**: 边界条件
- **错误路径**: 错误处理
- **并发**: 线程安全性
- **性能**: 时间敏感操作

### 不需要测试的内容

- **第三方代码**: 信任 Spring、Qt 和标准库
- **实现细节**: 测试行为，而非实现
- **UI 美观性**: 关注功能，而非视觉外观

### 测试隔离

- 每个测试应独立
- 使用 `@BeforeEach`/`@AfterEach` 进行设置/清理
- 避免测试间共享状态

---

## CI/CD 集成

### 持续集成

- **平台**: GitHub Actions / GitLab CI
- **触发**: Pull requests, main 分支推送
- **步骤**:
  1. 构建
  2. 运行测试
  3. 生成覆盖率报告
  4. 静态分析

### GitHub Actions 配置示例

```yaml
name: CI

on:
  push:
    branches: [main]
  pull_request:
    branches: [main]

jobs:
  backend-test:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v3
      - name: Set up JDK 8
        uses: actions/setup-java@v3
        with:
          java-version: '8'
          distribution: 'temurin'
      - name: Build and test
        run: cd backend-springboot && mvn test -DskipITs

  qt-test:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v3
      - name: Install Qt
        uses: jurplel/install-qt-action@v3
        with:
          version: '6.5.0'
          host: 'linux'
      - name: Build and test
        run: |
          cd client-qt-desktop
          mkdir build && cd build
          cmake .. -DBUILD_TESTS=ON
          cmake --build .
          ctest

  vue-test:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v3
      - name: Set up Node.js
        uses: actions/setup-node@v3
        with:
          node-version: '18'
      - name: Install dependencies
        run: cd client-vue-web && npm install
      - name: Run tests
        run: cd client-vue-web && npm test
```

---

## 测试审查清单

- ☑ 单元测试覆盖正常路径
- ☑ 单元测试覆盖边界情况
- ☑ 单元测试覆盖错误路径
- ☑ 集成测试覆盖跨模块工作流
- ☑ API 测试覆盖核心接口
- ☑ UI 测试覆盖组件交互
- ☑ 回归测试覆盖 Bug 修复
- ☑ 测试正确隔离
- ☑ 覆盖率达到目标要求
- ☑ 测试在所有平台通过
- ☑ CI/CD 流水线在每个 PR 上运行测试