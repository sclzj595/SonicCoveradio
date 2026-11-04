#pragma once

#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QFrame>
#include <QScrollArea>
#include <QStackedWidget>
#include <QJsonObject>
#include <QJsonArray>
#include <QVector>

#include "widgets/SCGlassWidget.h"
#include "widgets/SCCard.h"
#include "download/DownloadWidget.h"

class NetworkService;
class DownloadManager;
class SyncClient;
struct NetResponse;

/**
 * @brief 设置页面组件
 *
 * 提供应用设置功能，包括：通用设置、外观设置、快捷键设置、账号管理、下载设置、多端同步、关于。
 * 采用左侧导航 + 右侧内容的布局模式。
 *
 * @note 账号管理通过 NetworkService 实现
 * @note 下载管理通过 DownloadManager 实现
 * @note 跨端同步通过 SyncClient 实现
 */
class SettingsWidget : public SCGlassWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SettingsWidget)

public:
    /**
     * @brief 构造设置页面
     * @param net 网络服务（用于账号操作）
     * @param downloadMgr 下载管理器（用于下载设置）
     * @param syncClient 同步客户端（用于同步设置）
     * @param parent 父窗口
     */
    explicit SettingsWidget(NetworkService* net, DownloadManager* downloadMgr,
                           SyncClient* syncClient, QWidget* parent = nullptr);

    /** @brief 析构函数（取消飞行中的请求）*/
    ~SettingsWidget();

    /**
     * @brief 刷新账号信息
     *
     * 重新获取用户账号信息并更新显示。
     */
    void refreshAccount();

    /**
     * @brief 设置主题显示
     * @param dark 是否深色主题
     */
    void setTheme(bool dark);

signals:
    /** @brief 请求登出 */
    void logoutRequested();

    /** @brief 请求绑定网易云账号 */
    void neteaseBindRequested();

    /** @brief 请求切换主题 */
    void themeToggleRequested();

private:
    /** @brief 卡片上下文（用于创建设置卡片）*/
    struct CardCtx {
        SCCard* card;       ///< 卡片控件
        QVBoxLayout* layout; ///< 卡片布局
    };

    /** @brief 初始化 UI 布局 */
    void setupUi();

    /**
     * @brief 添加导航项
     * @param icon 图标
     * @param text 文字
     * @param index 页面索引
     */
    void addNavItem(const QString& icon, const QString& text, int index);

    /** @brief 配置迷你按钮样式 */
    void configureMiniButton(QPushButton* btn);

    /** @brief 设置活动导航项 */
    void setActiveNav(int index);

    /** @brief 刷新 Tab 内容 */
    void refreshTabContent(int index);

    /** @brief 创建设置卡片 */
    CardCtx makeCard(const QString& title) const;

    /** @brief 添加设置行 */
    void addSettingRow(QVBoxLayout* parent, const QString& key, const QString& val, bool hasAction = false);

    /** @brief 添加可编辑行 */
    QLabel* addEditableRow(QVBoxLayout* parent, const QString& key, const QString& val);

    /** @brief 添加快捷键行 */
    void addHotkeyRow(QVBoxLayout* parent, const QString& action, const QString& key);

    /** @brief 构建通用设置卡片 */
    void buildGeneralCards();

    /** @brief 构建外观设置卡片 */
    void buildAppearanceCards();

    /** @brief 构建快捷键设置卡片 */
    void buildHotkeyCards();

    /** @brief 构建账号设置卡片 */
    void buildAccountCards();

    /** @brief 构建下载设置卡片 */
    void buildDownloadCards();

    /** @brief 构建同步设置卡片 */
    void buildSyncCards();

    /** @brief 构建关于页面卡片 */
    void buildAboutCards();

    /** @brief 设置同步连接 */
    void setupSyncConnections();

    /** @brief 刷新同步 Tab */
    void refreshSyncTab();

    /** @brief 刷新设备列表 */
    void refreshDeviceList();

    /** @brief 获取用户资料 */
    void fetchProfile();

    /** @brief 获取网易云绑定状态 */
    void fetchNeteaseBindStatus();

    /** @brief 解除网易云绑定 */
    void unbindNetease();

    /**
     * @brief 网络响应回调
     * @param reqId 请求 ID
     * @param resp 网络响应数据
     */
    void onNetResponse(quint64 reqId, const NetResponse& resp);

    /**
     * @brief 同步状态变化回调
     * @param status 状态信息
     */
    void onSyncStatusChanged(const QString& status);

    /**
     * @brief 同步时间变化回调
     * @param isoTime ISO 时间字符串
     */
    void onSyncTimeChanged(const QString& isoTime);

private:
    NetworkService* m_net = nullptr;              ///< 网络服务
    DownloadManager* m_downloadMgr = nullptr;     ///< 下载管理器
    SyncClient* m_syncClient = nullptr;           ///< 同步客户端

    QVBoxLayout* m_navLayout = nullptr;           ///< 导航布局
    QVector<QPushButton*> m_navButtons;           ///< 导航按钮列表
    QStackedWidget* m_pageStack = nullptr;        ///< 页面堆栈
    QVBoxLayout* m_contentContainer = nullptr;    ///< 内容容器布局
    QLabel* m_titleLabel = nullptr;               ///< 标题标签

    QWidget* m_generalPage = nullptr;             ///< 通用设置页面
    QWidget* m_appearancePage = nullptr;          ///< 外观设置页面
    QWidget* m_hotkeyPage = nullptr;              ///< 快捷键设置页面
    QWidget* m_accountPage = nullptr;             ///< 账号设置页面
    QWidget* m_downloadPage = nullptr;            ///< 下载设置页面
    QWidget* m_syncPage = nullptr;                ///< 同步设置页面
    QWidget* m_aboutPage = nullptr;               ///< 关于页面

    QLabel* m_themeLabel = nullptr;               ///< 主题标签

    QLabel* m_accountUsername = nullptr;          ///< 用户名标签
    QLabel* m_accountEmail = nullptr;             ///< 邮箱标签
    QLabel* m_accountCreatedAt = nullptr;         ///< 注册时间标签

    QLabel* m_neteaseStatus = nullptr;            ///< 网易云绑定状态标签
    QWidget* m_neteaseBoundPanel = nullptr;       ///< 已绑定面板
    QWidget* m_neteaseUnboundPanel = nullptr;     ///< 未绑定面板
    QLabel* m_neteaseNickname = nullptr;          ///< 网易云昵称标签
    QPushButton* m_neteaseBindBtn = nullptr;      ///< 绑定按钮
    QPushButton* m_neteaseUnbindBtn = nullptr;    ///< 解绑按钮

    QPushButton* m_logoutBtn = nullptr;           ///< 退出登录按钮

    DownloadWidget* m_downloadWidget = nullptr;   ///< 下载管理 Widget

    QPushButton* m_syncEnabledBtn = nullptr;      ///< 同步开关按钮
    QPushButton* m_syncNowBtn = nullptr;          ///< 立即同步按钮
    QLabel* m_syncStatus = nullptr;               ///< 同步状态标签
    QLabel* m_syncLastSyncTime = nullptr;         ///< 上次同步时间标签
    QLabel* m_syncDeviceInfo = nullptr;           ///< 同步设备信息标签
    QWidget* m_deviceListContainer = nullptr;     ///< 设备列表容器
    QVBoxLayout* m_deviceListLayout = nullptr;    ///< 设备列表布局
    bool m_syncConnected = false;                 ///< 是否已连接同步信号

    quint64 m_profileReqId = 0;                   ///< 用户资料请求 ID
    quint64 m_bindStatusReqId = 0;                ///< 绑定状态请求 ID
    quint64 m_unbindReqId = 0;                    ///< 解绑请求 ID
};
