#pragma once

#include <QWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QLabel>
#include <QTimer>
#include <QProgressBar>
#include <QDialog>
#include <QVBoxLayout>
#include <QJsonObject>
#include <QHash>

class NetworkService;
class ThemeManager;
class HttpClient;
struct NetResponse;

class LoginWidget : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LoginWidget)

public:
    explicit LoginWidget(NetworkService* net, ThemeManager* themeManager,
                         HttpClient* httpClient, QWidget* parent = nullptr);

signals:
    void loginSuccess();

public slots:
    void onNetworkReady();

    /// 切换到网易云扫码绑定 Tab
    void switchToNeteaseTab();

private slots:
    void doLogin();
    void doRegister();
    void loadQr();
    void startPoll();
    void stopPoll();
    void startSync();
    void pollSyncProgress();
    void toggleTheme();

private:
    void setupUi();
    void buildLoginTab(QWidget* tab, QVBoxLayout* lay);
    void buildRegisterTab(QWidget* tab, QVBoxLayout* lay);
    void buildNeteaseTab(QWidget* tab, QVBoxLayout* lay);
    QLabel* makeErrLabel(QVBoxLayout* lay);  // 错误标签工厂
    void setLoginBusy(bool busy);
    /// @param emitLoginSuccess 是否在弹窗关闭后自动发出 loginSuccess() 信号
    ///        登录/注册流程传 true，扫码绑定流程传 false（由 pollSyncProgress 统一发出）
    void showSuccessDialog(const QString& title, const QString& msg, bool emitLoginSuccess = true);
    void onNetResponse(quint64 requestId, const NetResponse& resp);
    void handleLoginResponse(const NetResponse& resp);
    void handleRegisterResponse(const NetResponse& resp);
    void handleQrCreateResponse(const NetResponse& resp);
    void handleQrCheckResponse(const NetResponse& resp);
    void handleSyncResponse(const NetResponse& resp);
    void handleSyncPollResponse(const NetResponse& resp);
    void updateThemeBtn();

    NetworkService* m_net;
    ThemeManager* m_themeManager;
    HttpClient* m_httpClient;

    // ★ 请求 ID 追踪（reqId 由 NetworkService 统一生成）
    quint64 m_loginReqId = 0;
    quint64 m_registerReqId = 0;
    quint64 m_qrCreateReqId = 0;
    quint64 m_qrCheckReqId = 0;
    quint64 m_syncReqId = 0;
    quint64 m_syncPollReqId = 0;

    QTabWidget* m_tab;
    QLineEdit* m_loginUser;
    QLineEdit* m_loginPass;
    QLabel* m_loginErr;
    QPushButton* m_loginBtn;
    QLineEdit* m_regUser;
    QLineEdit* m_regNick;
    QLineEdit* m_regPass;
    QLineEdit* m_regPass2;
    QLabel* m_regErr;
    QPushButton* m_regBtn;
    QLabel* m_qrImg;
    QLabel* m_qrStatus;
    QPushButton* m_qrRefresh;
    QPushButton* m_themeBtn;
    QTimer* m_qrTimer;
    QString m_unikey;
    QLabel* m_syncStatus;
    QProgressBar* m_syncProgress;
    QTimer* m_syncTimer = nullptr;
    int m_syncPollCount = 0;                ///< 同步轮询计数（超时保护）
    static constexpr int SYNC_POLL_MAX = 80; ///< 最大轮询次数（120s）
    bool m_loginBusy = false;
    bool m_networkReady = false;
};
