#include "SettingsWidget.h"
#include "ui/widgets/SCGlassWidget.h"
#include "ui/widgets/SCCard.h"
#include "ui/widgets/SCSectionTitle.h"
#include "core/network/NetworkService.h"
#include "service/download/DownloadManager.h"   // ★ P0: 全局下载设置
#include "service/sync/SyncClient.h"           // ★ P0: 跨端同步客户端
#include "utils/Logger.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QFrame>
#include <QScrollArea>
#include <QLineEdit>
#include <QComboBox>
#include <QGroupBox>
#include <QSizePolicy>
#include <QDateTime>
#include <QFileDialog>     // ★ P0
#include <QSpinBox>        // ★ P0
#include <QCheckBox>       // ★ P0
#include <QSettings>       // ★ P0

SettingsWidget::SettingsWidget(NetworkService* net, DownloadManager* downloadMgr,
                               SyncClient* syncClient, QWidget* parent)
    : SCGlassWidget(parent)
    , m_net(net)
    , m_downloadMgr(downloadMgr)
    , m_syncClient(syncClient)
{
    // ★ 父控件是 QStackedWidget，必须 Expanding 才能拉伸填满
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setupUi();

    connect(m_net, &NetworkService::responseReceived,
            this, &SettingsWidget::onNetResponse, Qt::QueuedConnection);
}

SettingsWidget::~SettingsWidget()
{
    // ★ P0: 销毁前取消飞行中的请求，断开信号，防止 use-after-free
    if (m_net) {
        disconnect(m_net, &NetworkService::responseReceived,
                   this, &SettingsWidget::onNetResponse);
        if (m_profileReqId)     m_net->cancelRequest(m_profileReqId);
        if (m_bindStatusReqId)  m_net->cancelRequest(m_bindStatusReqId);
        if (m_unbindReqId)      m_net->cancelRequest(m_unbindReqId);
    }
}

SettingsWidget::CardCtx SettingsWidget::makeCard(const QString& title) const
{
    auto* card = new SCCard;
    card->setVariant(SCCard::Variant::Glass);
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(12);
    if (!title.isEmpty()) {
        auto* lbl = new QLabel(title);
        lbl->setObjectName("cardSectionTitle");
        layout->addWidget(lbl);
    }
    return { card, layout };
}

void SettingsWidget::setupUi()
{
    auto* outer = new QHBoxLayout(this);
    outer->setContentsMargins(32, 32, 32, 32);
    outer->setSpacing(24);

    // ===== 左侧导航栏（Apple Music 风格）=====
    constexpr int kSidebarWidth = 200;
    auto* navPanel = new SCGlassWidget;
    navPanel->setObjectName("settingsNav");
    navPanel->setFixedWidth(kSidebarWidth);
    navPanel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);

    m_navLayout = new QVBoxLayout(navPanel);
    m_navLayout->setContentsMargins(12, 16, 12, 16);
    m_navLayout->setSpacing(8);

    addNavItem(QString::fromUtf8("\u2699\uFE0F"), QString::fromUtf8("通用"), 0);
    addNavItem(QString::fromUtf8("\U0001F3A8"), QString::fromUtf8("外观"), 1);
    addNavItem(QString::fromUtf8("\u2328\uFE0F"), QString::fromUtf8("快捷键"), 2);
    addNavItem(QString::fromUtf8("\U0001F464"), QString::fromUtf8("账户"), 3);
    addNavItem(QString::fromUtf8("\u2B07\uFE0F"), QString::fromUtf8("下载"), 4);
    addNavItem(QString::fromUtf8("\U0001F504"), QString::fromUtf8("同步"), 5);  // ★ P0: 多端同步
    addNavItem(QString::fromUtf8("\u2139\uFE0F"), QString::fromUtf8("关于"), 6);

    m_navLayout->addStretch();

    outer->addWidget(navPanel, 0);

    // ===== 右侧内容区域 =====
    auto* rightPanel = new QFrame;
    rightPanel->setObjectName("settingsContent");
    rightPanel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* rightLayout = new QVBoxLayout(rightPanel);
    rightLayout->setContentsMargins(24, 24, 24, 24);
    rightLayout->setSpacing(16);

    m_titleLabel = new QLabel(QString::fromUtf8("通用设置"));
    m_titleLabel->setObjectName("sectionTitle");
    rightLayout->addWidget(m_titleLabel);

    // ★ QScrollArea + QStackedWidget 替代 delete-rebuild
    //   每个 Tab 是独立 QWidget 页面，切换时只 setCurrentIndex
    auto* scroll = new QScrollArea;
    scroll->setObjectName("settingsScroll");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    m_pageStack = new QStackedWidget;

    auto buildPage = [this](const QString& name) {
        auto* page = new QWidget;
        page->setObjectName(name);
        auto* lay = new QVBoxLayout(page);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setSpacing(16);
        return lay;
    };

    {
        m_contentContainer = buildPage("settingsGeneralPage");
        buildGeneralCards();
        m_generalPage = m_contentContainer->parentWidget();
        m_pageStack->addWidget(m_generalPage);
    }
    {
        m_contentContainer = buildPage("settingsAppearancePage");
        buildAppearanceCards();
        m_appearancePage = m_contentContainer->parentWidget();
        m_pageStack->addWidget(m_appearancePage);
    }
    {
        m_contentContainer = buildPage("settingsHotkeyPage");
        buildHotkeyCards();
        m_hotkeyPage = m_contentContainer->parentWidget();
        m_pageStack->addWidget(m_hotkeyPage);
    }
    {
        m_contentContainer = buildPage("settingsAccountPage");
        buildAccountCards();
        m_accountPage = m_contentContainer->parentWidget();
        m_pageStack->addWidget(m_accountPage);
    }
    {
        m_contentContainer = buildPage("settingsDownloadPage");
        buildDownloadCards();
        m_downloadPage = m_contentContainer->parentWidget();
        m_pageStack->addWidget(m_downloadPage);
    }
    {
        m_contentContainer = buildPage("settingsSyncPage");
        buildSyncCards();
        m_syncPage = m_contentContainer->parentWidget();
        m_pageStack->addWidget(m_syncPage);
    }
    {
        m_contentContainer = buildPage("settingsAboutPage");
        buildAboutCards();
        m_aboutPage = m_contentContainer->parentWidget();
        m_pageStack->addWidget(m_aboutPage);
    }

    m_contentContainer = nullptr;  // 不再用于写入
    scroll->setWidget(m_pageStack);
    rightLayout->addWidget(scroll, 1);

    outer->addWidget(rightPanel, 1);

    m_pageStack->setCurrentIndex(0);
    setActiveNav(0);
}

void SettingsWidget::addNavItem(const QString& icon, const QString& text, int index)
{
    auto* btn = new QPushButton;
    btn->setObjectName("settingsNavBtn");
    btn->setProperty("index", index);
    btn->setCursor(Qt::PointingHandCursor);
    btn->setFocusPolicy(Qt::TabFocus);
    btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    btn->setFixedHeight(48);

    auto* lay = new QHBoxLayout(btn);
    lay->setContentsMargins(16, 12, 16, 12);
    lay->setSpacing(12);

    QLabel* iconLbl = new QLabel(icon);
    iconLbl->setObjectName("navIcon");
    iconLbl->setFixedSize(22, 22);
    iconLbl->setAlignment(Qt::AlignCenter);
    lay->addWidget(iconLbl);

    QLabel* textLbl = new QLabel(text);
    textLbl->setObjectName("navText");
    textLbl->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    textLbl->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);
    textLbl->setWordWrap(false);
    lay->addWidget(textLbl, 1);

    connect(btn, &QPushButton::clicked, this, [this, index]() {
        setActiveNav(index);
        refreshTabContent(index);
    });

    m_navButtons.append(btn);
    m_navLayout->addWidget(btn);
}

void SettingsWidget::configureMiniButton(QPushButton* btn)
{
    if (!btn)
        return;
    btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    btn->setMinimumHeight(36);
    btn->setCursor(Qt::PointingHandCursor);
    btn->setFocusPolicy(Qt::TabFocus);
}

void SettingsWidget::setActiveNav(int index)
{
    for (int i = 0; i < m_navButtons.size(); ++i) {
        bool active = (i == index);
        m_navButtons[i]->setProperty("active", active);
        if (auto* s = m_navButtons[i]->style()) {
            s->unpolish(m_navButtons[i]);
            s->polish(m_navButtons[i]);
        }

        // ★ 同步设置内部 navText 的 navActive 属性，让 QSS 能切换颜色
        if (auto* textLbl = m_navButtons[i]->findChild<QLabel*>("navText")) {
            textLbl->setProperty("navActive", active);
            if (auto* s = textLbl->style()) {
                s->unpolish(textLbl);
                s->polish(textLbl);
            }
        }
    }
}

void SettingsWidget::refreshTabContent(int index)
{
    // ★ 切换到其他 Tab 前取消飞行中的请求，避免响应写入错误的页面
    if (m_profileReqId)     { m_net->cancelRequest(m_profileReqId);     m_profileReqId = 0; }
    if (m_bindStatusReqId)  { m_net->cancelRequest(m_bindStatusReqId);  m_bindStatusReqId = 0; }
    if (m_unbindReqId)      { m_net->cancelRequest(m_unbindReqId);      m_unbindReqId = 0; }

    m_pageStack->setCurrentIndex(index);

    switch (index) {
    case 0: m_titleLabel->setText(QString::fromUtf8("通用设置")); break;
    case 1: m_titleLabel->setText(QString::fromUtf8("外观设置")); break;
    case 2: m_titleLabel->setText(QString::fromUtf8("快捷键设置")); break;
    case 3:
        m_titleLabel->setText(QString::fromUtf8("账户设置"));
        fetchProfile();
        fetchNeteaseBindStatus();
        break;
    case 4: m_titleLabel->setText(QString::fromUtf8("下载管理")); break;
    case 5: m_titleLabel->setText(QString::fromUtf8("多端同步")); refreshSyncTab(); break;
    case 6: m_titleLabel->setText(QString::fromUtf8("关于")); break;
    }
}

// ============================================================
// 通用
// ============================================================
void SettingsWidget::buildGeneralCards()
{
    auto [playCard, playLayout] = makeCard(QString::fromUtf8("播放设置"));
    addSettingRow(playLayout, QString::fromUtf8("播放模式"), QString::fromUtf8("顺序播放"), true);
    addSettingRow(playLayout, QString::fromUtf8("自动播放"), QString::fromUtf8("开启"), true);
    m_contentContainer->addWidget(playCard);

    auto [netCard, netLayout] = makeCard(QString::fromUtf8("网络设置"));
    addSettingRow(netLayout, QString::fromUtf8("API 地址"), "http://localhost:8080");
    addSettingRow(netLayout, QString::fromUtf8("网易云代理"), "http://localhost:3000");
    m_contentContainer->addWidget(netCard);
}

// ============================================================
// 外观
// ============================================================
void SettingsWidget::buildAppearanceCards()
{
    auto [themeCard, themeLayout] = makeCard(QString::fromUtf8("主题"));
    {
        QHBoxLayout* row = new QHBoxLayout;
        QLabel* k = new QLabel(QString::fromUtf8("主题模式"));
        k->setObjectName("cardRowKey");
        row->addWidget(k);
        row->addStretch();
        m_themeLabel = new QLabel(QString::fromUtf8("深色"));
        m_themeLabel->setObjectName("cardRowValue");
        row->addWidget(m_themeLabel);
        QPushButton* btn = new QPushButton(QString::fromUtf8("切换"));
        btn->setObjectName("miniPrimaryBtn");
        configureMiniButton(btn);
        connect(btn, &QPushButton::clicked, this, &SettingsWidget::themeToggleRequested);
        row->addWidget(btn);
        themeLayout->addLayout(row);
    }
    addSettingRow(themeLayout, QString::fromUtf8("主题颜色"), QString::fromUtf8("紫色"), true);
    m_contentContainer->addWidget(themeCard);

    auto [fontCard, fontLayout] = makeCard(QString::fromUtf8("字体"));
    addSettingRow(fontLayout, QString::fromUtf8("字体大小"), "14px", true);
    m_contentContainer->addWidget(fontCard);
}

// ============================================================
// 快捷键
// ============================================================
void SettingsWidget::buildHotkeyCards()
{
    auto [hotkeyCard, hotkeyLayout] = makeCard(QString::fromUtf8("全局快捷键"));
    addHotkeyRow(hotkeyLayout, QString::fromUtf8("播放/暂停"), QString::fromUtf8("Ctrl + Space"));
    addHotkeyRow(hotkeyLayout, QString::fromUtf8("下一首"), QString::fromUtf8("Ctrl + →"));
    addHotkeyRow(hotkeyLayout, QString::fromUtf8("上一首"), QString::fromUtf8("Ctrl + ←"));
    addHotkeyRow(hotkeyLayout, QString::fromUtf8("音量+"), QString::fromUtf8("Ctrl + ↑"));
    addHotkeyRow(hotkeyLayout, QString::fromUtf8("音量-"), QString::fromUtf8("Ctrl + ↓"));
    addHotkeyRow(hotkeyLayout, QString::fromUtf8("静音"), QString::fromUtf8("Ctrl + M"));
    addHotkeyRow(hotkeyLayout, QString::fromUtf8("全屏歌词"), QString::fromUtf8("Ctrl + L"));
    addHotkeyRow(hotkeyLayout, QString::fromUtf8("打开设置"), QString::fromUtf8("Ctrl + ,"));
    m_contentContainer->addWidget(hotkeyCard);

    auto [tipCard, tipLayout] = makeCard(QString());
    QLabel* tip = new QLabel(QString::fromUtf8("提示：默认全局快捷键已生效。当前界面仅做展示，后续版本支持自定义修改。"));
    tip->setObjectName("cardNote");
    tipLayout->addWidget(tip);
    m_contentContainer->addWidget(tipCard);
}

// ============================================================
// 账户
// ============================================================
void SettingsWidget::buildAccountCards()
{
    // ----- 账户信息卡 -----
    auto [infoCard, infoLayout] = makeCard(QString::fromUtf8("账户信息"));
    m_accountUsername  = addEditableRow(infoLayout, QString::fromUtf8("用户名"), QString::fromUtf8("加载中..."));
    m_accountEmail     = addEditableRow(infoLayout, QString::fromUtf8("邮箱"), QString::fromUtf8("—"));
    m_accountCreatedAt = addEditableRow(infoLayout, QString::fromUtf8("注册时间"), QString::fromUtf8("—"));
    m_contentContainer->addWidget(infoCard);

    // ----- 网易云绑定卡 -----
    auto [neteaseCard, neteaseLayout] = makeCard(QString::fromUtf8("网易云音乐"));

    // — 状态行 —
    {
        QHBoxLayout* row = new QHBoxLayout;
        QLabel* keyLbl = new QLabel(QString::fromUtf8("绑定状态"));
        keyLbl->setObjectName("cardRowKey");
        row->addWidget(keyLbl);
        row->addStretch();
        m_neteaseStatus = new QLabel(QString::fromUtf8("加载中..."));
        m_neteaseStatus->setObjectName("cardRowValue");
        row->addWidget(m_neteaseStatus);
        neteaseLayout->addLayout(row);
    }

    // — 已绑定面板 —
    m_neteaseBoundPanel = new QWidget;
    auto* boundLayout = new QVBoxLayout(m_neteaseBoundPanel);
    boundLayout->setContentsMargins(0, 4, 0, 4);
    boundLayout->setSpacing(8);

    QHBoxLayout* nickRow = new QHBoxLayout;
    QLabel* nickKey = new QLabel(QString::fromUtf8("网易云昵称"));
    nickKey->setObjectName("cardRowKey");
    nickRow->addWidget(nickKey);
    nickRow->addStretch();
    m_neteaseNickname = new QLabel(QString::fromUtf8("—"));
    m_neteaseNickname->setObjectName("cardRowValue");
    nickRow->addWidget(m_neteaseNickname);
    boundLayout->addLayout(nickRow);

    m_neteaseUnbindBtn = new QPushButton(QString::fromUtf8("解除绑定"));
    m_neteaseUnbindBtn->setObjectName("miniDangerBtn");
    configureMiniButton(m_neteaseUnbindBtn);
    connect(m_neteaseUnbindBtn, &QPushButton::clicked, this, &SettingsWidget::unbindNetease);
    boundLayout->addWidget(m_neteaseUnbindBtn);

    m_neteaseBoundPanel->setVisible(false);
    neteaseLayout->addWidget(m_neteaseBoundPanel);

    // — 未绑定面板 —
    m_neteaseUnboundPanel = new QWidget;
    auto* unboundLayout = new QVBoxLayout(m_neteaseUnboundPanel);
    unboundLayout->setContentsMargins(0, 4, 0, 4);
    unboundLayout->setSpacing(8);

    QLabel* unboundTip = new QLabel(QString::fromUtf8("绑定网易云音乐后可同步你的歌单"));
    unboundTip->setObjectName("cardNote");
    unboundLayout->addWidget(unboundTip);

    m_neteaseBindBtn = new QPushButton(QString::fromUtf8("绑定网易云音乐"));
    m_neteaseBindBtn->setObjectName("miniPrimaryBtn");
    configureMiniButton(m_neteaseBindBtn);
    connect(m_neteaseBindBtn, &QPushButton::clicked, this, [this]() {
        LOG_INFO("[SettingsWidget]" << "netease bind requested");
        emit neteaseBindRequested();
    });
    unboundLayout->addWidget(m_neteaseBindBtn);

    m_neteaseUnboundPanel->setVisible(true);
    neteaseLayout->addWidget(m_neteaseUnboundPanel);

    m_contentContainer->addWidget(neteaseCard);

    // ----- 安全卡 -----
    auto [secureCard, secureLayout] = makeCard(QString::fromUtf8("安全"));

    QPushButton* pwdBtn = new QPushButton(QString::fromUtf8("修改密码"));
    pwdBtn->setObjectName("miniPrimaryBtn");
    configureMiniButton(pwdBtn);
    secureLayout->addWidget(pwdBtn);

    m_logoutBtn = new QPushButton(QString::fromUtf8("退出登录"));
    m_logoutBtn->setObjectName("miniDangerBtn");
    configureMiniButton(m_logoutBtn);
    connect(m_logoutBtn, &QPushButton::clicked, this, &SettingsWidget::logoutRequested);
    secureLayout->addWidget(m_logoutBtn);

    m_contentContainer->addWidget(secureCard);
}

// ============================================================
// 下载
// ============================================================
void SettingsWidget::buildDownloadCards()
{
    // ===== 卡片 1：全局下载设置 =====
    auto [settingsCard, settingsLayout] = makeCard(QString::fromUtf8("下载设置"));

    // 下载路径
    {
        QHBoxLayout* row = new QHBoxLayout;
        auto* k = new QLabel(QString::fromUtf8("保存路径"));
        k->setObjectName("cardRowKey");
        row->addWidget(k);
        row->addStretch();
        QLineEdit* edit = new QLineEdit(m_downloadMgr ? m_downloadMgr->downloadDir() : QString());
        edit->setObjectName("cardRowValue");
        edit->setReadOnly(true);
        edit->setMinimumWidth(280);
        row->addWidget(edit);
        QPushButton* browse = new QPushButton(QString::fromUtf8("浏览..."));
        browse->setObjectName("miniPrimaryBtn");
        configureMiniButton(browse);
        connect(browse, &QPushButton::clicked, this, [this, edit]() {
            QString dir = QFileDialog::getExistingDirectory(
                nullptr, QString::fromUtf8("选择下载目录"),
                m_downloadMgr ? m_downloadMgr->downloadDir() : QString());
            if (!dir.isEmpty() && m_downloadMgr) {
                m_downloadMgr->setDownloadDir(dir);
                edit->setText(m_downloadMgr->downloadDir());
            }
        });
        row->addWidget(browse);
        settingsLayout->addLayout(row);
    }

    // 并发数
    {
        QHBoxLayout* row = new QHBoxLayout;
        auto* k = new QLabel(QString::fromUtf8("最大并发数"));
        k->setObjectName("cardRowKey");
        row->addWidget(k);
        row->addStretch();
        QSpinBox* spin = new QSpinBox;
        spin->setObjectName("settingCombo");
        spin->setRange(1, 8);
        spin->setValue(m_downloadMgr ? m_downloadMgr->maxConcurrent() : 3);
        spin->setSuffix(QString::fromUtf8(" 个任务"));
        connect(spin, qOverload<int>(&QSpinBox::valueChanged), this, [this](int v) {
            if (m_downloadMgr) m_downloadMgr->setMaxConcurrent(v);
        });
        row->addWidget(spin);
        settingsLayout->addLayout(row);
    }

    QLabel* tip = new QLabel(QString::fromUtf8("说明：修改后将立即生效；进行中的任务不受影响。"));
    tip->setObjectName("cardNote");
    settingsLayout->addWidget(tip);

    m_contentContainer->addWidget(settingsCard);

    // ===== 卡片 2：任务列表 =====
    auto [listCard, listLayout] = makeCard(QString());
    listLayout->setContentsMargins(16, 16, 16, 16);
    listLayout->setSpacing(12);

    m_downloadWidget = new DownloadWidget(m_downloadMgr, this, false);
    listLayout->addWidget(m_downloadWidget, 1);

    m_contentContainer->addWidget(listCard);
}

// ============================================================
// 多端同步（★ P0: 完整实现 — 对接 SyncClient 单例）
// ============================================================
void SettingsWidget::buildSyncCards()
{
    // ===== 卡片 1：同步控制 =====
    auto [ctrlCard, ctrlLayout] = makeCard(QString::fromUtf8("多端同步"));

    // 总开关行
    {
        QHBoxLayout* row = new QHBoxLayout;
        auto* k = new QLabel(QString::fromUtf8("启用同步"));
        k->setObjectName("cardRowKey");
        row->addWidget(k);
        row->addStretch();

        m_syncEnabledBtn = new QPushButton;
        m_syncEnabledBtn->setObjectName("miniPrimaryBtn");
        m_syncEnabledBtn->setCheckable(true);
        if (m_syncClient) {
            m_syncEnabledBtn->setChecked(m_syncClient->syncEnabled());
            m_syncEnabledBtn->setText(m_syncClient->syncEnabled()
                ? QString::fromUtf8("已开启") : QString::fromUtf8("已关闭"));
        }
        configureMiniButton(m_syncEnabledBtn);

        connect(m_syncEnabledBtn, &QPushButton::toggled, this, [this](bool on) {
            if (m_syncClient) {
                m_syncClient->setSyncEnabled(on);
            }
            m_syncEnabledBtn->setText(on ? QString::fromUtf8("已开启") : QString::fromUtf8("已关闭"));
        });
        row->addWidget(m_syncEnabledBtn);
        ctrlLayout->addLayout(row);
    }

    // 同步项配置
    {
        QLabel* itemsTitle = new QLabel(QString::fromUtf8("同步内容"));
        itemsTitle->setObjectName("cardSubTitle");
        ctrlLayout->addWidget(itemsTitle);

        struct Item { SyncClient::SyncItem item; QString name; };
        const Item items[] = {
            { SyncClient::Playlist,    QString::fromUtf8("歌单")       },
            { SyncClient::Likes,       QString::fromUtf8("红心")       },
            { SyncClient::History,     QString::fromUtf8("历史")       },
            { SyncClient::Progress,    QString::fromUtf8("播放进度")   },
            { SyncClient::Preferences, QString::fromUtf8("偏好")       }
        };
        for (const auto& it : items) {
            QCheckBox* cb = new QCheckBox(it.name);
            cb->setObjectName("syncItem");
            if (m_syncClient) {
                cb->setChecked(m_syncClient->isSyncItemEnabled(it.item));
                cb->setEnabled(m_syncClient->syncEnabled());
            }
            connect(cb, &QCheckBox::toggled, this, [this, item = it.item](bool on) {
                if (m_syncClient) m_syncClient->setSyncItemEnabled(item, on);
            });
            connect(m_syncEnabledBtn, &QPushButton::toggled, cb, &QCheckBox::setEnabled);
            ctrlLayout->addWidget(cb);
        }
    }

    // 立即同步 + 状态
    {
        QHBoxLayout* row = new QHBoxLayout;
        m_syncNowBtn = new QPushButton(QString::fromUtf8("立即同步"));
        m_syncNowBtn->setObjectName("miniPrimaryBtn");
        configureMiniButton(m_syncNowBtn);
        connect(m_syncNowBtn, &QPushButton::clicked, this, [this]() {
            if (m_syncClient) {
                m_syncClient->pushNow();
                m_syncClient->pollNow();
            }
            if (m_syncStatus) m_syncStatus->setText(QString::fromUtf8("正在同步..."));
        });
        connect(m_syncEnabledBtn, &QPushButton::toggled, m_syncNowBtn, &QPushButton::setEnabled);
        m_syncNowBtn->setEnabled(m_syncClient && m_syncClient->syncEnabled());
        row->addWidget(m_syncNowBtn);
        row->addStretch();

        m_syncStatus = new QLabel(QString::fromUtf8("就绪"));
        m_syncStatus->setObjectName("cardRowValue");
        row->addWidget(m_syncStatus);
        ctrlLayout->addLayout(row);

        QHBoxLayout* lastRow = new QHBoxLayout;
        QLabel* lastKey = new QLabel(QString::fromUtf8("上次同步"));
        lastKey->setObjectName("cardRowKey");
        lastRow->addWidget(lastKey);
        lastRow->addStretch();
        m_syncLastSyncTime = new QLabel(QString::fromUtf8("—"));
        m_syncLastSyncTime->setObjectName("cardRowValue");
        lastRow->addWidget(m_syncLastSyncTime);
        ctrlLayout->addLayout(lastRow);
    }

    QLabel* tip = new QLabel(
        QString::fromUtf8("说明：基于 Redis 24h 短期存储；任意设备开始播放，其他设备可立即接管。"));
    tip->setObjectName("cardNote");
    tip->setWordWrap(true);
    ctrlLayout->addWidget(tip);

    m_contentContainer->addWidget(ctrlCard);

    // ===== 卡片 2：当前设备信息 =====
    auto [devCard, devLayout] = makeCard(QString::fromUtf8("当前设备"));

    if (m_syncClient) {
        addSettingRow(devLayout, QString::fromUtf8("设备名称"), m_syncClient->deviceName());
        addSettingRow(devLayout, QString::fromUtf8("设备 ID"), m_syncClient->deviceId().left(20) + "...");
    }
    addSettingRow(devLayout, QString::fromUtf8("平台"), "Qt Desktop");

    QHBoxLayout* statusRow = new QHBoxLayout;
    QLabel* netLabel = new QLabel(QString::fromUtf8("同步服务"));
    netLabel->setObjectName("cardRowKey");
    statusRow->addWidget(netLabel);
    statusRow->addStretch();
    m_syncDeviceInfo = new QLabel(m_syncClient && m_syncClient->isRunning()
        ? QString::fromUtf8("运行中") : QString::fromUtf8("未启动"));
    m_syncDeviceInfo->setObjectName("cardRowValue");
    statusRow->addWidget(m_syncDeviceInfo);
    devLayout->addLayout(statusRow);

    m_contentContainer->addWidget(devCard);

    // ===== 卡片 3：已连接设备列表 =====
    auto [devListCard, devListLayout] = makeCard(QString::fromUtf8("已连接设备"));
    m_deviceListContainer = new QWidget;
    m_deviceListLayout = new QVBoxLayout(m_deviceListContainer);
    m_deviceListLayout->setContentsMargins(0, 0, 0, 0);
    m_deviceListLayout->setSpacing(8);
    QLabel* placeholder = new QLabel(QString::fromUtf8("点击「刷新设备列表」加载"));
    placeholder->setObjectName("cardRowValue");
    m_deviceListLayout->addWidget(placeholder);

    devListLayout->addWidget(m_deviceListContainer);

    QPushButton* refreshDevBtn = new QPushButton(QString::fromUtf8("刷新设备列表"));
    refreshDevBtn->setObjectName("miniButton");
    configureMiniButton(refreshDevBtn);
    connect(refreshDevBtn, &QPushButton::clicked, this, [this]() {
        if (m_syncClient) m_syncClient->listDevices();
    });
    devListLayout->addWidget(refreshDevBtn);

    m_contentContainer->addWidget(devListCard);

    setupSyncConnections();
}

void SettingsWidget::setupSyncConnections()
{
    if (m_syncConnected || !m_syncClient) return;
    m_syncConnected = true;

    connect(m_syncClient, &SyncClient::syncStatusChanged,
            this, &SettingsWidget::onSyncStatusChanged);
    connect(m_syncClient, &SyncClient::lastSyncTimeChanged,
            this, &SettingsWidget::onSyncTimeChanged);
    connect(m_syncClient, &SyncClient::started, this, [this]() {
        if (m_syncDeviceInfo)
            m_syncDeviceInfo->setText(QString::fromUtf8("运行中"));
    });
    connect(m_syncClient, &SyncClient::stopped, this, [this]() {
        if (m_syncDeviceInfo)
            m_syncDeviceInfo->setText(QString::fromUtf8("已停止"));
    });
    connect(m_syncClient, &SyncClient::devicesListChanged,
            this, [this](const QJsonArray& devices) {
        refreshDeviceList();
        // 更新设备列表 UI
        if (!m_deviceListLayout) return;
        // 清空旧内容
        QLayoutItem* item;
        while ((item = m_deviceListLayout->takeAt(0)) != nullptr) {
            delete item->widget();
            delete item;
        }
        if (devices.isEmpty()) {
            QLabel* empty = new QLabel(QString::fromUtf8("暂无其他设备"));
            empty->setObjectName("cardRowValue");
            m_deviceListLayout->addWidget(empty);
            return;
        }
        for (const QJsonValue& v : devices) {
            QJsonObject dev = v.toObject();
            QString name = dev["deviceName"].toString();
            if (name.isEmpty()) name = dev["deviceId"].toString().left(16);
            QString platform = dev["platform"].toString();
            if (platform.isEmpty()) platform = dev["deviceId"].toString().contains("web") ? "Web" : "Qt";
            bool online = dev["online"].toBool(true);
            QString lastSeen = dev["lastSeenAt"].toString();
            if (lastSeen.isEmpty()) lastSeen = dev["updatedAt"].toString();

            QHBoxLayout* row = new QHBoxLayout;
            QLabel* dot = new QLabel(online ? QString::fromUtf8("●") : QString::fromUtf8("○"));
            dot->setStyleSheet(QString("color: %1; font-size: 14px;").arg(
                online ? "#4CAF50" : "#888"));
            row->addWidget(dot);

            QVBoxLayout* info = new QVBoxLayout;
            QLabel* nameLbl = new QLabel(name);
            nameLbl->setObjectName("cardRowKey");
            info->addWidget(nameLbl);

            QString detail = platform;
            if (!lastSeen.isEmpty()) detail += " · " + lastSeen.left(19);
            QLabel* detailLbl = new QLabel(detail);
            detailLbl->setObjectName("cardRowValue");
            detailLbl->setStyleSheet("color: #888; font-size: 11px;");
            info->addWidget(detailLbl);
            row->addLayout(info);
            row->addStretch();

            QLabel* statusLbl = new QLabel(online ? QString::fromUtf8("在线") : QString::fromUtf8("离线"));
            statusLbl->setObjectName("cardRowValue");
            row->addWidget(statusLbl);

            QFrame* frame = new QFrame;
            frame->setLayout(row);
            m_deviceListLayout->addWidget(frame);
        }
    });
}

void SettingsWidget::refreshSyncTab()
{
    if (!m_syncClient) return;
    if (m_syncEnabledBtn) {
        bool on = m_syncClient->syncEnabled();
        m_syncEnabledBtn->blockSignals(true);
        m_syncEnabledBtn->setChecked(on);
        m_syncEnabledBtn->setText(on ? QString::fromUtf8("已开启") : QString::fromUtf8("已关闭"));
        m_syncEnabledBtn->blockSignals(false);
    }
    if (m_syncDeviceInfo)
        m_syncDeviceInfo->setText(m_syncClient->isRunning() ? QString::fromUtf8("运行中") : QString::fromUtf8("未启动"));
    if (m_syncStatus)
        m_syncStatus->setText(QString::fromUtf8("就绪"));
    if (m_syncClient && m_syncClient->isRunning())
        m_syncClient->listDevices();
}

void SettingsWidget::refreshDeviceList()
{
    if (m_syncClient && m_syncClient->isRunning())
        m_syncClient->listDevices();
}

void SettingsWidget::onSyncStatusChanged(const QString& status)
{
    if (m_syncStatus) m_syncStatus->setText(status);
}

void SettingsWidget::onSyncTimeChanged(const QString& isoTime)
{
    if (m_syncLastSyncTime) {
        QDateTime dt = QDateTime::fromString(isoTime, Qt::ISODate);
        m_syncLastSyncTime->setText(dt.isValid()
            ? dt.toString("MM-dd HH:mm:ss")
            : isoTime);
    }
}

// ============================================================
// 关于
// ============================================================
void SettingsWidget::buildAboutCards()
{
    auto [aboutCard, aboutLayout] = makeCard(QString::fromUtf8("关于 SonicCoveradio"));
    addSettingRow(aboutLayout, QString::fromUtf8("版本"), "v0.2.0-beta");
    addSettingRow(aboutLayout, QString::fromUtf8("技术栈"), "Qt6.5 + SpringBoot 2.7 + Vue3 + Vite5");
    addSettingRow(aboutLayout, QString::fromUtf8("音源"), QString::fromUtf8("网易云音乐代理 + MinIO 自有"));
    addSettingRow(aboutLayout, QString::fromUtf8("数据"), "MySQL 8.0 + Redis 6.4 (RedisSearch)");
    addSettingRow(aboutLayout, QString::fromUtf8("开发者"), QString::fromUtf8("© 2026 SonicCoveradio"));
    QLabel* note = new QLabel(QString::fromUtf8("个人音乐流媒体项目 · 仅供学习交流"));
    note->setObjectName("cardNote");
    aboutLayout->addWidget(note);
    m_contentContainer->addWidget(aboutCard);

    auto [updateCard, updateLayout] = makeCard(QString::fromUtf8("检查更新"));
    QLabel* updateStatus = new QLabel(QString::fromUtf8("当前已是最新版本"));
    updateStatus->setObjectName("cardRowValue");
    updateLayout->addWidget(updateStatus);
    QPushButton* checkBtn = new QPushButton(QString::fromUtf8("检查更新"));
    checkBtn->setObjectName("miniPrimaryBtn");
    configureMiniButton(checkBtn);
    updateLayout->addWidget(checkBtn);
    m_contentContainer->addWidget(updateCard);
}

// ============================================================
// 辅助方法
// ============================================================
void SettingsWidget::addSettingRow(QVBoxLayout* parent, const QString& key, const QString& val, bool hasAction)
{
    QHBoxLayout* row = new QHBoxLayout;
    QLabel* k = new QLabel(key);
    k->setObjectName("cardRowKey");
    row->addWidget(k);
    row->addStretch();
    if (hasAction) {
        QComboBox* combo = new QComboBox;
        combo->setObjectName("settingCombo");
        combo->addItem(val);
        row->addWidget(combo);
    } else {
        QLabel* v = new QLabel(val);
        v->setObjectName("cardRowValue");
        row->addWidget(v);
    }
    parent->addLayout(row);
}

QLabel* SettingsWidget::addEditableRow(QVBoxLayout* parent, const QString& key, const QString& val)
{
    QHBoxLayout* row = new QHBoxLayout;
    QLabel* k = new QLabel(key);
    k->setObjectName("cardRowKey");
    row->addWidget(k);
    row->addStretch();
    QLabel* v = new QLabel(val);
    v->setObjectName("cardRowValue");
    row->addWidget(v);
    parent->addLayout(row);
    return v;
}

void SettingsWidget::addHotkeyRow(QVBoxLayout* parent, const QString& action, const QString& key)
{
    QHBoxLayout* row = new QHBoxLayout;
    QLabel* actionLbl = new QLabel(action);
    actionLbl->setObjectName("cardRowKey");
    row->addWidget(actionLbl);
    row->addStretch();

    QLineEdit* keyEdit = new QLineEdit(key);
    keyEdit->setObjectName("hotkeyInput");
    keyEdit->setReadOnly(true);
    keyEdit->setFixedWidth(140);
    row->addWidget(keyEdit);

    QPushButton* editBtn = new QPushButton(QString::fromUtf8("修改"));
    editBtn->setObjectName("miniPrimaryBtn");
    configureMiniButton(editBtn);
    row->addWidget(editBtn);

    parent->addLayout(row);
}

void SettingsWidget::setTheme(bool dark)
{
    m_themeLabel->setText(dark ? QString::fromUtf8("深色") : QString::fromUtf8("浅色"));
}

void SettingsWidget::refreshAccount()
{
    // 由外部（MainWindow）在登录成功后调用
    // ★ P0: 取消旧请求避免 ID 覆盖导致旧响应误处理
    if (m_profileReqId)    { m_net->cancelRequest(m_profileReqId);    m_profileReqId = 0; }
    if (m_bindStatusReqId) { m_net->cancelRequest(m_bindStatusReqId); m_bindStatusReqId = 0; }
    fetchProfile();
    fetchNeteaseBindStatus();
}

// ============================================================
// 网络请求
// ============================================================
void SettingsWidget::fetchProfile()
{
    if (!m_net->isLoggedIn()) {
        if (m_accountUsername)  m_accountUsername->setText(QString::fromUtf8("未登录"));
        if (m_accountEmail)     m_accountEmail->setText("—");
        if (m_accountCreatedAt) m_accountCreatedAt->setText("—");
        return;
    }

    LOG_DEBUG("[SettingsWidget]" << "fetching profile");
    auto req = NetRequest::makeGet(0, "/auth/profile", "settings");
    m_profileReqId = m_net->send(req);
}

void SettingsWidget::fetchNeteaseBindStatus()
{
    if (!m_net->isLoggedIn()) {
        if (m_neteaseStatus) m_neteaseStatus->setText(QString::fromUtf8("未登录"));
        if (m_neteaseBoundPanel)  m_neteaseBoundPanel->setVisible(false);
        if (m_neteaseUnboundPanel) m_neteaseUnboundPanel->setVisible(true);
        return;
    }

    LOG_DEBUG("[SettingsWidget]" << "fetching netease bind status");
    auto req = NetRequest::makeGet(0, "/netease/bind/status", "settings");
    m_bindStatusReqId = m_net->send(req);
}

void SettingsWidget::unbindNetease()
{
    if (!m_net->isLoggedIn()) {
        LOG_WARN("[SettingsWidget] unbindNetease called while not logged in");
        return;
    }
    LOG_INFO("[SettingsWidget]" << "unbinding netease");
    auto req = NetRequest::makeGet(0, "/netease/bind/unbind", "settings");
    m_unbindReqId = m_net->send(req);

    if (m_neteaseUnbindBtn)
        m_neteaseUnbindBtn->setEnabled(false);
}

// ============================================================
// 响应处理
// ============================================================
void SettingsWidget::onNetResponse(quint64 requestId, const NetResponse& resp)
{
    if (!resp.isHttpOk()) {
        LOG_WARN("[SettingsWidget]" << "onNetResponse non-ok, reqId=" << requestId
                 << " http=" << resp.httpStatusCode
                 << " error=" << resp.errorString
                 << " timeout=" << resp.isTimeout);
        // ★ P0: 非 OK 响应也需清理对应的请求 ID，防止残留
        if (requestId == m_profileReqId)     m_profileReqId = 0;
        if (requestId == m_bindStatusReqId)  m_bindStatusReqId = 0;
        if (requestId == m_unbindReqId)      m_unbindReqId = 0;
        return;
    }

    QJsonObject data = resp.jsonData;

    // 后端统一使用 Result<T> 包装：{ code: 200, data: {...} }
    QJsonObject body;
    if (data.contains("data")) {
        if (data["data"].isObject())
            body = data["data"].toObject();
        else
            body = data;  // 某些接口直接返回 data
    } else {
        body = data;
    }

    // ====== 用户信息 ======
    if (requestId == m_profileReqId) {
        m_profileReqId = 0;

        if (m_accountUsername) {
            QString name = body["username"].toString();
            if (!name.isEmpty())
                m_accountUsername->setText(name);
            else
                m_accountUsername->setText(body["nickname"].toString(QString::fromUtf8("未知")));
        }
        if (m_accountEmail) {
            QString email = body["email"].toString();
            m_accountEmail->setText(email.isEmpty() ? QString::fromUtf8("未设置") : email);
        }
        if (m_accountCreatedAt) {
            QString created = body["createTime"].toString();
            if (!created.isEmpty()) {
                QDateTime dt = QDateTime::fromString(created, Qt::ISODate);
                m_accountCreatedAt->setText(dt.isValid()
                    ? dt.toString("yyyy-MM-dd")
                    : created);
            } else {
                m_accountCreatedAt->setText("—");
            }
        }
        LOG_DEBUG("[SettingsWidget]" << "profile loaded");
        return;
    }

    // ====== 网易云绑定状态 ======
    if (requestId == m_bindStatusReqId) {
        m_bindStatusReqId = 0;

        bool bound = !body.isEmpty() && body.contains("neteaseUid");
        if (m_neteaseStatus) {
            m_neteaseStatus->setText(bound
                ? QString::fromUtf8("已绑定")
                : QString::fromUtf8("未绑定"));
        }
        if (m_neteaseBoundPanel)   m_neteaseBoundPanel->setVisible(bound);
        if (m_neteaseUnboundPanel) m_neteaseUnboundPanel->setVisible(!bound);

        if (bound && m_neteaseNickname) {
            QString nick = body["neteaseNickname"].toString();
            m_neteaseNickname->setText(nick.isEmpty() ? QString::fromUtf8("—") : nick);
        }
        LOG_DEBUG("[SettingsWidget]" << "netease bind status loaded, bound=" << bound);
        return;
    }

    // ====== 解除绑定 ======
    if (requestId == m_unbindReqId) {
        m_unbindReqId = 0;
        // 重新拉取绑定状态
        fetchNeteaseBindStatus();
        LOG_INFO("[SettingsWidget]" << "netease unbind success");
        return;
    }
}
