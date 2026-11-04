#pragma once

#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QProgressBar>
#include <QListWidget>
#include <QJsonObject>
#include <QJsonArray>

class NetworkService;
class LocalMusicScanner;

/**
 * @brief 本地音乐页面组件
 *
 * 展示本地扫描到的音乐文件列表。
 * 支持播放本地音乐文件和扫描新目录。
 *
 * @note 数据来源：LocalMusicScanner（扫描本地文件系统）
 */
class LocalMusicWidget : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LocalMusicWidget)

public:
    /**
     * @brief 构造本地音乐页面
     * @param net 网络服务（保留接口）
     * @param scanner 本地音乐扫描器（用于扫描本地文件）
     * @param parent 父窗口
     */
    explicit LocalMusicWidget(NetworkService* net, LocalMusicScanner* scanner, QWidget* parent = nullptr);

    /**
     * @brief 刷新本地音乐列表
     *
     * 重新加载本地音乐数据并更新显示。
     */
    void refresh();

signals:
    /**
     * @brief 请求播放指定歌曲
     * @param song 歌曲 JSON 对象
     */
    void playRequested(const QJsonObject& song);

private:
    /** @brief 初始化 UI 布局 */
    void setupUi();

    /** @brief 加载本地音乐数据 */
    void loadLocalMusic();

    /** @brief 开始扫描目录 */
    void startScan();

    /**
     * @brief 扫描进度回调
     * @param found 已发现文件数
     * @param indexed 已索引文件数
     * @param currentFile 当前扫描文件
     */
    void onScanProgress(int found, int indexed, const QString& currentFile);

    /**
     * @brief 扫描完成回调
     * @param found 发现文件数
     * @param indexed 新增文件数
     */
    void onScanFinished(int found, int indexed);

private:
    NetworkService* m_net = nullptr;           ///< 网络服务
    LocalMusicScanner* m_scanner = nullptr;    ///< 本地音乐扫描器

    QLabel* m_title = nullptr;                 ///< 标题标签
    QLabel* m_countLabel = nullptr;            ///< 数量标签
    QPushButton* m_scanBtn = nullptr;          ///< 扫描按钮
    QProgressBar* m_progressBar = nullptr;     ///< 扫描进度条
    QLabel* m_currentFileLabel = nullptr;      ///< 当前扫描文件标签
    QListWidget* m_list = nullptr;             ///< 音乐列表
    QJsonArray m_data;                         ///< 本地音乐数据
};
