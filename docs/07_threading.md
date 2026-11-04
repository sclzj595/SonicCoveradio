# SonicCoveradio 线程模型

## 概述

本文档定义了 SonicCoveradio 的线程模型，包括后端和前端的线程管理策略。

---

## 后端线程模型

### SpringBoot 默认线程模型

#### Tomcat 线程池

- **最大线程数**: 200
- **接受队列**: 100
- **用途**: 处理 HTTP 请求

#### 异步任务线程池

通过 `@EnableAsync` 和 `AsyncConfig` 配置：

```java
@Configuration
@EnableAsync
public class AsyncConfig {
    
    @Bean(name = "asyncExecutor")
    public Executor asyncExecutor() {
        ThreadPoolTaskExecutor executor = new ThreadPoolTaskExecutor();
        executor.setCorePoolSize(4);
        executor.setMaxPoolSize(8);
        executor.setQueueCapacity(100);
        executor.setThreadNamePrefix("Async-");
        executor.initialize();
        return executor;
    }
}
```

#### 网易云同步线程池

```java
@Bean(name = "neteaseSyncExecutor")
public Executor neteaseSyncExecutor() {
    ThreadPoolTaskExecutor executor = new ThreadPoolTaskExecutor();
    executor.setCorePoolSize(2);
    executor.setMaxPoolSize(4);
    executor.setQueueCapacity(100);
    executor.setThreadNamePrefix("NeteaseSync-");
    executor.initialize();
    return executor;
}
```

### 线程安全模块

| 模块 | 线程安全 | 说明 |
|------|----------|------|
| Controller | 是 | Spring 管理的单例，无状态 |
| Service | 是 | 无状态服务 |
| Facade | 是 | 使用线程安全的 SDK |
| Mapper | 是 | MyBatis-Plus 保证线程安全 |
| RedisTemplate | 是 | 线程安全 |
| OkHttpClient | 是 | 线程安全 |

### 线程隔离策略

- **HTTP 请求**: Tomcat 线程池
- **异步任务**: 专用异步线程池
- **网易云同步**: 专用同步线程池
- **定时任务**: Spring Scheduler

---

## Qt 客户端线程模型

### 线程类型

#### GUI 线程

**职责**：
- 所有 UI 操作（QWidget、QPainter 等）
- 事件处理
- UI 组件生命周期管理

**限制**：
- 只有 GUI 线程可以创建、修改或销毁 QWidget 实例
- 不允许阻塞操作
- 必须始终保持响应

#### Worker 线程

**职责**：
- CPU 密集型任务（计算、数据处理）
- 后台操作
- 长时间运行的任务

**限制**：
- 无 UI 操作
- 使用 `Dispatcher` 更新 UI

#### Network 线程

**职责**：
- 网络 I/O（HTTP、WebSocket、TCP）
- Socket 操作
- 下载/上传任务

**限制**：
- 无 UI 操作
- 使用信号-槽更新 UI

### 线程安全模块

| 模块 | 线程安全 | 说明 |
|------|----------|------|
| AudioEngine | 是 | 使用 QMutex 保护状态 |
| HttpClient | 是 | 使用 Qt 线程安全的网络 API |
| NetworkService | 是 | 使用信号-槽通信 |
| ThemeManager | 否 | 仅 GUI 线程 |
| PlaybackStateMachine | 是 | 使用 QMutex 保护状态 |

### 跨线程通信

#### Dispatcher 模式

使用 `Dispatcher` 安全地在 GUI 线程上执行代码：

```cpp
// 从 worker 线程
Dispatcher::invoke([]() {
    // 此代码在 GUI 线程上运行
    m_label->setText("Result ready");
});
```

#### Signal-Slot 机制

Qt 的信号-槽机制自动处理跨线程通信：

```cpp
class NetworkWorker : public QObject {
    Q_OBJECT
signals:
    void resultReady(const QString& data);
};

// 在 GUI 线程
NetworkWorker* worker = new NetworkWorker();
worker->moveToThread(m_networkThread);
connect(worker, &NetworkWorker::resultReady, this, [](const QString& data) {
    m_label->setText(data);
});
```

### 线程池

#### 全局线程池

```cpp
class ThreadPool {
public:
    static QThreadPool* instance();
    
    template<typename F>
    static void run(F&& f) {
        instance()->start(new QRunnableWrapper(std::forward<F>(f)));
    }
};
```

---

## Vue Web 线程模型

### 单线程模型

Vue3 运行在浏览器的单线程环境中：

- 所有 JavaScript 代码在主线程执行
- DOM 操作在主线程执行
- 网络请求是异步的，但回调在主线程执行

### 异步处理

#### Promise/async-await

```javascript
async function fetchMusic(id) {
    const response = await axios.get(`/api/web/music/${id}`);
    return response.data;
}
```

#### Web Worker

对于 CPU 密集型任务，使用 Web Worker：

```javascript
// main.js
const worker = new Worker('lyric-parser-worker.js');
worker.postMessage(rawLyric);
worker.onmessage = (e) => {
    console.log('Parsed lyric:', e.data);
};
```

### 状态管理

- 使用 Pinia 管理全局状态
- 状态变更在主线程执行
- 使用 Vue 的响应式系统自动更新 UI

---

## 线程安全最佳实践

### 后端

#### 使用无状态设计

```java
@Service
public class MusicService {
    // 无成员变量，所有依赖通过构造函数注入
    private final MusicMapper musicMapper;
    
    public MusicService(MusicMapper musicMapper) {
        this.musicMapper = musicMapper;
    }
    
    public Result<MusicDetailVO> getMusicById(String id) {
        // 无状态操作
        MusicEntity entity = musicMapper.selectById(id);
        return Ok(MusicDetailVO.fromEntity(entity));
    }
}
```

#### 避免共享可变状态

```java
// 错误：共享可变状态
@Service
public class BadService {
    private int counter = 0;
    
    public void increment() {
        counter++; // 线程不安全
    }
}

// 正确：使用线程安全的方式
@Service
public class GoodService {
    private final AtomicInteger counter = new AtomicInteger(0);
    
    public void increment() {
        counter.incrementAndGet(); // 线程安全
    }
}
```

### Qt 客户端

#### 使用 QMutex 保护共享资源

```cpp
class AudioEngine : public QObject {
public:
    void setVolume(int volume) {
        QMutexLocker locker(&m_mutex);
        m_volume = volume;
    }
    
    int volume() const {
        QMutexLocker locker(&m_mutex);
        return m_volume;
    }
    
private:
    mutable QMutex m_mutex;
    int m_volume = 100;
};
```

#### 使用 QReadWriteLock 优化读多写少场景

```cpp
class PlaybackSession {
public:
    QString currentMusic() const {
        QReadLocker locker(&m_lock);
        return m_currentMusic;
    }
    
    void setCurrentMusic(const QString& music) {
        QWriteLocker locker(&m_lock);
        m_currentMusic = music;
    }
    
private:
    mutable QReadWriteLock m_lock;
    QString m_currentMusic;
};
```

### Vue Web

#### 使用 Vue 的响应式系统

```javascript
import { ref } from 'vue';

const count = ref(0); // Vue 自动处理响应式

function increment() {
    count.value++; // 自动触发 UI 更新
}
```

#### 避免长时间阻塞

```javascript
// 错误：阻塞主线程
function processData(data) {
    // 长时间计算，阻塞 UI
    return heavyComputation(data);
}

// 正确：使用 setTimeout 分批处理
function processDataAsync(data) {
    return new Promise((resolve) => {
        setTimeout(() => {
            const result = heavyComputation(data);
            resolve(result);
        }, 0);
    });
}
```

---

## 禁止的做法

### 跨线程 Widget 访问

**禁止**：
```cpp
// 在 worker 线程
QWidget* widget = new QWidget(); // WRONG
widget->show(); // WRONG
```

**正确**：
```cpp
// 在 worker 线程
Dispatcher::invoke([]() {
    QWidget* widget = new QWidget();
    widget->show();
});
```

### 阻塞 GUI 线程

**禁止**：
```cpp
// 在 GUI 线程
QThread::sleep(5000); // Blocks UI
```

**正确**：
```cpp
auto future = ThreadPool::run([]() {
    return heavyOperation();
});
// 使用信号-槽处理结果
```

### 共享可变状态

**禁止**：
```java
// 无同步共享
@Service
public class BadService {
    private List<String> cache = new ArrayList<>(); // 线程不安全
    
    public void add(String item) {
        cache.add(item); // 线程不安全
    }
}
```

**正确**：
```java
@Service
public class GoodService {
    private final ConcurrentLinkedQueue<String> cache = new ConcurrentLinkedQueue<>();
    
    public void add(String item) {
        cache.add(item); // 线程安全
    }
}
```

---

## 线程模型审查清单

### 后端

- ☑ 使用无状态服务设计
- ☑ 使用线程安全的集合类
- ☑ 异步任务使用专用线程池
- ☑ RedisTemplate 操作线程安全
- ☑ 定时任务使用 Spring Scheduler

### Qt 客户端

- ☑ UI 操作仅在 GUI 线程执行
- ☑ 使用 `QMutexLocker` 自动解锁
- ☑ 信号-槽连接处理跨线程
- ☑ 网络请求在工作线程执行
- ☑ 无未同步的全局可变状态

### Vue Web

- ☑ 使用 async-await 处理异步操作
- ☑ 使用 Vue 响应式系统管理状态
- ☑ 避免长时间阻塞主线程
- ☑ CPU 密集型任务使用 Web Worker
- ☑ 使用 Pinia 管理全局状态