#include "LoginWidget.h"
#include "core/network/NetworkService.h"
#include "core/network/HttpClient.h"
#include "core/theme/ThemeManager.h"

#include <QApplication>
#include <QStyle>
#include <QIcon>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QJsonObject>
#include <QPixmap>
#include <QBuffer>
#include <QProgressBar>
#include <QTimer>
#include <QDebug>
#include <QUrlQuery>
#include <QJsonDocument>
#include "utils/Logger.hpp"
#include <algorithm>

LoginWidget::LoginWidget(NetworkService* net, ThemeManager* themeManager,
                         HttpClient* httpClient, QWidget* parent)
    : QWidget(parent)
    , m_net(net)
    , m_themeManager(themeManager)
    , m_httpClient(httpClient)
    , m_qrTimer(nullptr)
{
    setWindowIcon(QIcon(":/icon-dark.png"));
    setupUi();

    connect(m_net, &NetworkService::responseReceived, this, &LoginWidget::onNetResponse, Qt::QueuedConnection);

    connect(m_tab, &QTabWidget::currentChanged, this, [this](int idx) {
        if (m_tab->tabText(idx) == QString::fromUtf8("网易云")) {
            loadQr();
            startPoll();
        } else {
            stopPoll();
        }
    });
}

void LoginWidget::setupUi()
{
    QVBoxLayout* outer = new QVBoxLayout(this);
    outer->setAlignment(Qt::AlignCenter);

    QWidget* card = new QWidget;
    card->setObjectName("loginCard");
    card->setFixedWidth(400);
    QVBoxLayout* cl = new QVBoxLayout(card);
    cl->setContentsMargins(40, 40, 40, 40);
    cl->setSpacing(16);

    QLabel* brand = new QLabel("SonicCoveradio");
    brand->setObjectName("title");
    brand->setAlignment(Qt::AlignCenter);
    cl->addWidget(brand);

    QLabel* slogan = new QLabel(QString::fromUtf8("聆听每一刻的心跳"));
    slogan->setObjectName("subtitle");
    slogan->setAlignment(Qt::AlignCenter);
    cl->addWidget(slogan);

    m_themeBtn = new QPushButton;
    m_themeBtn->setObjectName("themeToggleBtn");
    m_themeBtn->setFixedSize(32, 32);
    m_themeBtn->setCursor(Qt::PointingHandCursor);
    m_themeBtn->setFocusPolicy(Qt::TabFocus);
    connect(m_themeBtn, &QPushButton::clicked, this, &LoginWidget::toggleTheme);
    connect(m_themeManager, &ThemeManager::themeChanged, this, &LoginWidget::updateThemeBtn);
    updateThemeBtn();

    QHBoxLayout* themeRow = new QHBoxLayout;
    themeRow->addStretch();
    themeRow->addWidget(m_themeBtn);
    cl->addLayout(themeRow);

    m_tab = new QTabWidget;
    m_tab->setDocumentMode(true);
    cl->addWidget(m_tab);

    // ★ 委托给子方法
    {
        QWidget* tab = new QWidget;
        QVBoxLayout* lay = new QVBoxLayout(tab);
        lay->setContentsMargins(0, 16, 0, 0);
        lay->setSpacing(12);
        buildLoginTab(tab, lay);
        m_tab->addTab(tab, QString::fromUtf8("登录"));
    }
    {
        QWidget* tab = new QWidget;
        QVBoxLayout* lay = new QVBoxLayout(tab);
        lay->setContentsMargins(0, 16, 0, 0);
        lay->setSpacing(12);
        buildRegisterTab(tab, lay);
        m_tab->addTab(tab, QString::fromUtf8("注册"));
    }
    {
        QWidget* tab = new QWidget;
        QVBoxLayout* lay = new QVBoxLayout(tab);
        lay->setContentsMargins(0, 16, 0, 0);
        lay->setSpacing(12);
        lay->setAlignment(Qt::AlignCenter);
        buildNeteaseTab(tab, lay);
        m_tab->addTab(tab, QString::fromUtf8("网易云"));
    }

    outer->addWidget(card);

    m_loginBtn->setEnabled(false);
    m_loginBtn->setText(QString::fromUtf8("等待网络就绪..."));
    m_regBtn->setEnabled(false);
    m_regBtn->setText(QString::fromUtf8("等待网络就绪..."));
}

QLabel* LoginWidget::makeErrLabel(QVBoxLayout* lay)
{
    auto* lbl = new QLabel;
    lbl->setObjectName("errLabel");
    lbl->setVisible(false);
    lay->addWidget(lbl);
    return lbl;
}

void LoginWidget::buildLoginTab(QWidget*, QVBoxLayout* ll)
{
    m_loginUser = new QLineEdit;
    m_loginUser->setPlaceholderText(QString::fromUtf8("用户名"));
    ll->addWidget(m_loginUser);
    m_loginPass = new QLineEdit;
    m_loginPass->setPlaceholderText(QString::fromUtf8("密码"));
    m_loginPass->setEchoMode(QLineEdit::Password);
    ll->addWidget(m_loginPass);
    m_loginErr = makeErrLabel(ll);
    m_loginBtn = new QPushButton(QString::fromUtf8("登录"));
    m_loginBtn->setObjectName("primaryBtn");
    connect(m_loginBtn, &QPushButton::clicked, this, &LoginWidget::doLogin);
    connect(m_loginPass, &QLineEdit::returnPressed, this, &LoginWidget::doLogin);
    ll->addWidget(m_loginBtn);
}

void LoginWidget::buildRegisterTab(QWidget*, QVBoxLayout* rl)
{
    m_regUser = new QLineEdit;
    m_regUser->setPlaceholderText(QString::fromUtf8("用户名（至少3个字符）"));
    rl->addWidget(m_regUser);
    m_regNick = new QLineEdit;
    m_regNick->setPlaceholderText(QString::fromUtf8("昵称（选填）"));
    rl->addWidget(m_regNick);
    m_regPass = new QLineEdit;
    m_regPass->setPlaceholderText(QString::fromUtf8("密码（至少6个字符）"));
    m_regPass->setEchoMode(QLineEdit::Password);
    rl->addWidget(m_regPass);
    m_regPass2 = new QLineEdit;
    m_regPass2->setPlaceholderText(QString::fromUtf8("确认密码"));
    m_regPass2->setEchoMode(QLineEdit::Password);
    rl->addWidget(m_regPass2);
    m_regErr = makeErrLabel(rl);
    m_regBtn = new QPushButton(QString::fromUtf8("注册"));
    m_regBtn->setObjectName("primaryBtn");
    connect(m_regBtn, &QPushButton::clicked, this, &LoginWidget::doRegister);
    connect(m_regPass2, &QLineEdit::returnPressed, this, &LoginWidget::doRegister);
    rl->addWidget(m_regBtn);
}

void LoginWidget::buildNeteaseTab(QWidget*, QVBoxLayout* nl)
{
    m_qrImg = new QLabel;
    m_qrImg->setFixedSize(180, 180);
    m_qrImg->setAlignment(Qt::AlignCenter);
    m_qrImg->setText(QString::fromUtf8("加载中..."));
    nl->addWidget(m_qrImg, 0, Qt::AlignCenter);
    m_qrStatus = new QLabel;
    m_qrStatus->setAlignment(Qt::AlignCenter);
    m_qrStatus->setObjectName("errLabel");
    nl->addWidget(m_qrStatus);
    m_qrRefresh = new QPushButton(QString::fromUtf8("刷新二维码"));
    m_qrRefresh->setObjectName("primaryBtn");
    m_qrRefresh->setVisible(false);
    connect(m_qrRefresh, &QPushButton::clicked, this, [this]() {
        m_unikey.clear(); loadQr(); startPoll();
    });
    nl->addWidget(m_qrRefresh, 0, Qt::AlignCenter);
    m_syncStatus = new QLabel;
    m_syncStatus->setAlignment(Qt::AlignCenter);
    m_syncStatus->setVisible(false);
    nl->addWidget(m_syncStatus);
    m_syncProgress = new QProgressBar;
    m_syncProgress->setRange(0, 100);
    m_syncProgress->setValue(0);
    m_syncProgress->setVisible(false);
    m_syncProgress->setTextVisible(true);
    nl->addWidget(m_syncProgress);
}

void LoginWidget::onNetResponse(quint64 requestId, const NetResponse& resp)
{
    if (requestId == m_loginReqId)     { m_loginReqId = 0;     handleLoginResponse(resp);      return; }
    if (requestId == m_registerReqId)  { m_registerReqId = 0;  handleRegisterResponse(resp);   return; }
    if (requestId == m_qrCreateReqId)  { m_qrCreateReqId = 0;  handleQrCreateResponse(resp);   return; }
    if (requestId == m_qrCheckReqId)   {                         handleQrCheckResponse(resp);    return; }
    if (requestId == m_syncReqId)      {                         handleSyncResponse(resp);       return; }
    if (requestId == m_syncPollReqId)  {                         handleSyncPollResponse(resp);   return; }
}

void LoginWidget::handleLoginResponse(const NetResponse& resp)
{
    setLoginBusy(false);
    if (resp.isHttpOk() && resp.jsonData.contains("accessToken")) {
        QString accessToken = resp.jsonData["accessToken"].toString();
        QString refreshToken = resp.jsonData["refreshToken"].toString();
        qint64 userId = resp.jsonData["userId"].toVariant().toLongLong();
        m_net->setToken(accessToken, refreshToken, userId);
        m_httpClient->setToken(accessToken, refreshToken, userId);
        showSuccessDialog(QString::fromUtf8("登录成功"),
                          QString::fromUtf8("欢迎回来，") + m_loginUser->text().trimmed());
    } else {
        if (resp.isNetworkFail())
            m_loginErr->setText(QString::fromUtf8("网络请求失败"));
        else if (resp.jsonData.contains("__msg__"))
            m_loginErr->setText(resp.jsonData["__msg__"].toString());
        else
            m_loginErr->setText(QString::fromUtf8("用户名或密码错误"));
        m_loginErr->setVisible(true);
    }
}

void LoginWidget::handleRegisterResponse(const NetResponse& resp)
{
    setLoginBusy(false);
    if (resp.isHttpOk() && resp.jsonData.contains("accessToken")) {
        QString accessToken = resp.jsonData["accessToken"].toString();
        QString refreshToken = resp.jsonData["refreshToken"].toString();
        qint64 userId = resp.jsonData["userId"].toVariant().toLongLong();
        m_net->setToken(accessToken, refreshToken, userId);
        m_httpClient->setToken(accessToken, refreshToken, userId);
        QString nick = m_regNick->text().trimmed();
        QString user = m_regUser->text().trimmed();
        showSuccessDialog(QString::fromUtf8("注册成功"),
                          QString::fromUtf8("欢迎加入，") + (nick.isEmpty() ? user : nick));
    } else if (resp.isNetworkFail()) {
        m_regErr->setText(QString::fromUtf8("网络请求失败"));
        m_regErr->setVisible(true);
    } else {
        m_regErr->setText(resp.jsonData["__msg__"].toString(QString::fromUtf8("注册失败")));
        m_regErr->setVisible(true);
    }
}

void LoginWidget::handleQrCreateResponse(const NetResponse& resp)
{
    if (resp.isHttpOk() && !resp.jsonData.isEmpty()) {
        m_unikey = resp.jsonData["unikey"].toString();
        QString img = resp.jsonData["qrImg"].toString();
        if (!img.isEmpty()) {
            if (img.startsWith("data:")) img = img.mid(img.indexOf(",") + 1);
            QPixmap pix; pix.loadFromData(QByteArray::fromBase64(img.toUtf8()));
            if (!pix.isNull())
                m_qrImg->setPixmap(pix.scaled(180, 180, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            else
                m_qrImg->setText(QString::fromUtf8("二维码加载失败"));
        }
        m_qrStatus->setText(QString::fromUtf8("请使用网易云音乐 App 扫码"));
    } else {
        m_unikey.clear();
        m_qrImg->setText(QString::fromUtf8("获取失败"));
        m_qrStatus->setText(QString::fromUtf8("获取二维码失败"));
        m_qrRefresh->setVisible(true);
    }
}

void LoginWidget::handleQrCheckResponse(const NetResponse& resp)
{
    if (!resp.isHttpOk() || resp.jsonData.isEmpty()) return;
    int c = resp.jsonData["code"].toInt();
    if (c == 803) {
        stopPoll();
        m_qrStatus->setText(QString::fromUtf8("扫码成功！欢迎 %1").arg(resp.jsonData["nickname"].toString()));
        if (resp.jsonData.contains("accessToken")) {
            QString accessToken = resp.jsonData["accessToken"].toString();
            QString refreshToken = resp.jsonData["refreshToken"].toString();
            qint64 userId = resp.jsonData["userId"].toVariant().toLongLong();
            m_net->setToken(accessToken, refreshToken, userId);
            m_httpClient->setToken(accessToken, refreshToken, userId);
        }
        showSuccessDialog(QString::fromUtf8("扫码绑定成功"),
                          QString::fromUtf8("欢迎，") + resp.jsonData["nickname"].toString(QString::fromUtf8("网易云用户")),
                          false);
        startSync();
    } else if (c == 802) {
        m_qrStatus->setText(QString::fromUtf8("请在手机上确认登录"));
    } else if (c == 801) {
        m_qrStatus->setText(QString::fromUtf8("已扫码，请在手机上确认"));
    } else if (c == 800 || c == 4004) {
        stopPoll();
        m_qrStatus->setText(QString::fromUtf8("二维码已过期，请刷新"));
        m_qrRefresh->setVisible(true);
    }
}

void LoginWidget::handleSyncResponse(const NetResponse& resp)
{
    if (resp.isHttpOk() && resp.jsonData.contains("recordId")) {
        m_syncStatus->setText(QString::fromUtf8("同步进行中..."));
        m_syncProgress->setValue(10);
        pollSyncProgress();
    } else {
        LOG_INFO("[LoginWidget] sync trigger failed, fallback redirect after 2s");
        m_syncStatus->setText(QString::fromUtf8("同步触发失败"));
        QTimer::singleShot(2000, this, [this]() { emit loginSuccess(); });
    }
}

void LoginWidget::handleSyncPollResponse(const NetResponse& resp)
{
    if (!resp.isHttpOk() || resp.jsonData.isEmpty()) return;
    if (!resp.jsonData.contains("status")) return;
    QString status = resp.jsonData["status"].toString();
    int total   = resp.jsonData["total"].toInt();
    int success = resp.jsonData["successCount"].toInt();
    int failed  = resp.jsonData["failedCount"].toInt();
    if (total > 0) m_syncProgress->setValue((std::min)(100, (success + failed) * 100 / total));
    if (status == "success") {
        m_syncStatus->setText(QString::fromUtf8("同步完成！共 %1 首").arg(total));
        m_syncProgress->setValue(100);
        if (m_syncTimer) { m_syncTimer->stop(); m_syncTimer->deleteLater(); m_syncTimer = nullptr; }
        QTimer::singleShot(1500, this, [this]() { emit loginSuccess(); });
    } else if (status == "failed") {
        m_syncStatus->setText(QString::fromUtf8("同步失败"));
        if (m_syncTimer) { m_syncTimer->stop(); m_syncTimer->deleteLater(); m_syncTimer = nullptr; }
        QTimer::singleShot(2000, this, [this]() { emit loginSuccess(); });
    } else {
        m_syncStatus->setText(QString::fromUtf8("同步进行中... (%1/%2)")
                              .arg(success).arg(total > 0 ? QString::number(total) : "?"));
    }
}

void LoginWidget::onNetworkReady()
{
    m_networkReady = true;
    m_loginBtn->setEnabled(true);
    m_loginBtn->setText(QString::fromUtf8("登录"));
    m_regBtn->setEnabled(true);
    m_regBtn->setText(QString::fromUtf8("注册"));
    setLoginBusy(false);
}

void LoginWidget::setLoginBusy(bool busy)
{
    m_loginBusy = busy;
    m_loginBtn->setEnabled(!busy && m_networkReady);
    m_regBtn->setEnabled(!busy && m_networkReady);
    m_loginBtn->setText(busy ? QString::fromUtf8("登录中...") : QString::fromUtf8("登录"));
    m_regBtn->setText(busy ? QString::fromUtf8("处理中...") : QString::fromUtf8("注册"));
    m_loginUser->setEnabled(!busy);
    m_loginPass->setEnabled(!busy);
    m_regUser->setEnabled(!busy);
    m_regNick->setEnabled(!busy);
    m_regPass->setEnabled(!busy);
    m_regPass2->setEnabled(!busy);
}

void LoginWidget::doLogin()
{
    if (m_loginBusy || !m_networkReady) return;
    QString user = m_loginUser->text().trimmed();
    QString pass = m_loginPass->text();
    if (user.isEmpty() || pass.isEmpty()) {
        m_loginErr->setText(QString::fromUtf8("请填写用户名和密码"));
        m_loginErr->setVisible(true);
        return;
    }
    m_loginErr->setVisible(false);
    setLoginBusy(true);

    NetRequest req = NetRequest::makePost(0, "/auth/login",
        QJsonObject{{"username", user}, {"password", pass}}, "login");
    req.timeoutMs = 10000;
    m_loginReqId = m_net->send(req);
}

void LoginWidget::doRegister()
{
    if (m_loginBusy || !m_networkReady) return;
    QString user = m_regUser->text().trimmed();
    QString pass = m_regPass->text();
    QString pass2 = m_regPass2->text();
    if (user.size() < 3) { m_regErr->setText(QString::fromUtf8("用户名至少3个字符")); m_regErr->setVisible(true); return; }
    if (pass.size() < 6) { m_regErr->setText(QString::fromUtf8("密码至少6个字符")); m_regErr->setVisible(true); return; }
    if (pass != pass2) { m_regErr->setText(QString::fromUtf8("两次密码不一致")); m_regErr->setVisible(true); return; }
    m_regErr->setVisible(false);
    setLoginBusy(true);

    QJsonObject body;
    body["username"] = user;
    body["password"] = pass;
    if (!m_regNick->text().trimmed().isEmpty())
        body["nickname"] = m_regNick->text().trimmed();

    NetRequest req = NetRequest::makePost(0, "/auth/register", body, "register");
    req.timeoutMs = 10000;
    m_registerReqId = m_net->send(req);
}

void LoginWidget::loadQr()
{
    m_qrImg->setText(QString::fromUtf8("加载中..."));
    m_qrImg->setPixmap(QPixmap());
    m_qrStatus->setText("");
    m_qrRefresh->setVisible(false);
    m_syncStatus->setVisible(false);
    m_syncProgress->setVisible(false);

    NetRequest req = NetRequest::makeGet(0, "/netease/qr/create", "qr-create");
    req.extraHeaders["X-Platform-User-Id"] = m_net->isLoggedIn() ? QString::number(m_net->userId()) : "0";
    m_qrCreateReqId = m_net->send(req);
}

void LoginWidget::startPoll()
{
    stopPoll();
    m_qrTimer = new QTimer(this);
    connect(m_qrTimer, &QTimer::timeout, this, [this]() {
        if (m_unikey.isEmpty()) return;
        NetRequest req = NetRequest::makeGet(0,
            "/netease/qr/check?unikey=" + QString(QUrl::toPercentEncoding(m_unikey)), "qr-check");
        req.extraHeaders["X-Platform-User-Id"] = m_net->isLoggedIn() ? QString::number(m_net->userId()) : "0";
        req.timeoutMs = 3000;
        m_qrCheckReqId = m_net->send(req);
    });
    m_qrTimer->start(1500);
}

void LoginWidget::stopPoll()
{
    if (m_qrTimer) { m_qrTimer->stop(); m_qrTimer->deleteLater(); m_qrTimer = nullptr; }
    m_qrCheckReqId = 0;
}

void LoginWidget::startSync()
{
    m_syncStatus->setVisible(true);
    m_syncProgress->setVisible(true);
    m_syncProgress->setValue(0);
    if (!m_net->isLoggedIn()) {
        LOG_INFO("[LoginWidget] startSync: not logged in, fallback redirect after 2s");
        m_syncStatus->setText(QString::fromUtf8("请先登录账号"));
        m_syncProgress->setVisible(false);
        // ★ Fallback：无法触发同步时，2s 后仍跳转首页（不阻塞用户进入）
        QTimer::singleShot(2000, this, [this]() { emit loginSuccess(); });
        return;
    }
    m_syncStatus->setText(QString::fromUtf8("正在触发同步..."));
    NetRequest req = NetRequest::makePost(0, "/netease/sync/playlists", QJsonObject(), "sync");
    m_syncReqId = m_net->send(req);
}

void LoginWidget::pollSyncProgress()
{
    if (m_syncTimer) { m_syncTimer->stop(); m_syncTimer->deleteLater(); }
    m_syncTimer = new QTimer(this);
    m_syncTimer->setInterval(1500);
    m_syncPollCount = 0;  // ★ 重置超时计数器
    connect(m_syncTimer, &QTimer::timeout, this, [this]() {
        // ★ 超时保护：最多轮询 SYNC_POLL_MAX 次（120s），超时后强制跳转首页
        if (++m_syncPollCount > SYNC_POLL_MAX) {
            LOG_INFO("[LoginWidget] sync poll timeout after {} polls, forcing redirect", m_syncPollCount);
            m_syncStatus->setText(QString::fromUtf8("同步超时，稍后可在歌单页重试"));
            if (m_syncTimer) { m_syncTimer->stop(); m_syncTimer->deleteLater(); m_syncTimer = nullptr; }
            QTimer::singleShot(2000, this, [this]() { emit loginSuccess(); });
            return;
        }
        NetRequest req = NetRequest::makeGet(0, "/netease/sync/latest", "sync-poll");
        m_syncPollReqId = m_net->send(req);
    });
    m_syncTimer->start();
}

void LoginWidget::showSuccessDialog(const QString& title, const QString& msg, bool emitLoginSuccess)
{
    QDialog* dlg = new QDialog(this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    dlg->setModal(true);
    dlg->setFixedSize(340, 200);
    dlg->setObjectName("successDialog");

    QVBoxLayout* lo = new QVBoxLayout(dlg);
    lo->setContentsMargins(28, 24, 28, 20);
    lo->setSpacing(8);
    lo->setAlignment(Qt::AlignCenter);

    QLabel* icon = new QLabel;
    icon->setFixedSize(56, 56);
    icon->setAlignment(Qt::AlignCenter);
    icon->setPixmap(QApplication::style()->standardIcon(QStyle::SP_DialogApplyButton).pixmap(56, 56));
    lo->addWidget(icon, 0, Qt::AlignCenter);

    QLabel* titleLbl = new QLabel(title);
    titleLbl->setAlignment(Qt::AlignCenter);
    titleLbl->setObjectName("successDialogTitle");
    lo->addWidget(titleLbl);

    QLabel* msgLbl = new QLabel(msg);
    msgLbl->setAlignment(Qt::AlignCenter);
    msgLbl->setObjectName("successDialogMsg");
    lo->addWidget(msgLbl);

    dlg->show();
    // ★ 扫码绑定流程：不在此处发出 loginSuccess，交给 pollSyncProgress 统一发出
    //    登录/注册流程：弹窗 1.8s 后关闭并发出 loginSuccess → MainWindow::showEnteringOverlay
    QTimer::singleShot(1800, dlg, [dlg, this, emitLoginSuccess]() {
        dlg->accept();
        if (emitLoginSuccess) emit loginSuccess();
    });
}

void LoginWidget::toggleTheme()
{
    m_themeManager->toggle();
}

void LoginWidget::updateThemeBtn()
{
    QString theme = m_themeManager->currentTheme();
    m_themeBtn->setText(theme == "dark" ? QString::fromUtf8("\xF0\x9F\x8C\x9E") : QString::fromUtf8("\xF0\x9F\x8C\x99"));
}

void LoginWidget::switchToNeteaseTab()
{
    for (int i = 0; i < m_tab->count(); ++i) {
        if (m_tab->tabText(i) == QString::fromUtf8("\xE7\xBD\x91\xE6\x98\x93\xE4\xBA\x91")) {
            m_tab->setCurrentIndex(i);
            loadQr();
            startPoll();
            break;
        }
    }
}
