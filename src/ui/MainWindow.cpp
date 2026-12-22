#include "MainWindow.h"

#include "LoginDialog.h"
#include "MapPage.h"
#include "PlaceDialog.h"
#include "PlaceManagerPage.h"
#include "RoadDialog.h"
#include "RoadManagerPage.h"
#include "service/AuthService.h"
#include "service/MapService.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QStackedWidget>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QWidget>

namespace ui {

MainWindow::MainWindow(service::MapService* mapService, service::AuthService* authService,
                       QWidget* parent)
    : QMainWindow(parent),
      mapService_(mapService),
      authService_(authService) {
    setWindowTitle(QStringLiteral("校园导航与路线规划系统（东校区 · 西校区）"));
    resize(1280, 760);   // 课程要求 1280x720 及以上核心操作可用
    setMinimumSize(1120, 680);  // 防止缩得过小导致布局挤压不可用

    auto* central = new QWidget(this);
    auto* rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    QWidget* topBar = new QWidget(this);
    topBar->setObjectName(QStringLiteral("topBar"));
    auto* topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(12, 8, 12, 8);

    // 应用图标（resources 自绘图案，替代 emoji：跨机器渲染更一致）
    auto* titleIcon = new QLabel(this);
    titleIcon->setPixmap(QPixmap(QStringLiteral(":/resources/icon.png"))
                             .scaled(22, 22, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    titleLabel_ = new QLabel(QStringLiteral("校园导航系统"), this);
    titleLabel_->setObjectName(QStringLiteral("appTitle"));
    authLabel_ = new QLabel(this);
    authLabel_->setObjectName(QStringLiteral("authLabel"));

    pageBtns_[0] = new QPushButton(QStringLiteral("校园地图"), this);
    pageBtns_[1] = new QPushButton(QStringLiteral("地点管理"), this);
    pageBtns_[2] = new QPushButton(QStringLiteral("道路管理"), this);
    pageBtns_[0]->setObjectName(QStringLiteral("navButton"));
    pageBtns_[1]->setObjectName(QStringLiteral("navButton"));
    pageBtns_[2]->setObjectName(QStringLiteral("navButton"));
    pageBtns_[0]->setCheckable(true);
    pageBtns_[1]->setCheckable(true);
    pageBtns_[2]->setCheckable(true);

    loginBtn_ = new QPushButton(QStringLiteral("管理员登录"), this);
    loginBtn_->setObjectName(QStringLiteral("primaryButton"));
    logoutBtn_ = new QPushButton(QStringLiteral("退出登录"), this);
    logoutBtn_->setObjectName(QStringLiteral("dangerButton"));
    logoutBtn_->hide();

    topLayout->addWidget(titleIcon);
    topLayout->addWidget(titleLabel_);
    topLayout->addSpacing(16);
    topLayout->addWidget(authLabel_);
    topLayout->addStretch();
    topLayout->addWidget(pageBtns_[0]);
    topLayout->addWidget(pageBtns_[1]);
    topLayout->addWidget(pageBtns_[2]);
    topLayout->addSpacing(12);
    topLayout->addWidget(loginBtn_);
    topLayout->addWidget(logoutBtn_);

    rootLayout->addWidget(topBar);

    // 状态栏用永久 QLabel 承载消息，便于按语义分色（成功绿/失败红/信息灰）
    statusLabel_ = new QLabel(this);
    statusBar()->addWidget(statusLabel_, 1);

    stack_ = new QStackedWidget(central);
    rootLayout->addWidget(stack_, 1);
    setCentralWidget(central);

    buildPages();

    connect(loginBtn_, &QPushButton::clicked, this, &MainWindow::onLoginClicked);
    connect(logoutBtn_, &QPushButton::clicked, this, &MainWindow::onLogoutClicked);
    for (int i = 0; i < 3; ++i) {
        connect(pageBtns_[i], &QPushButton::clicked, this, [this, i]() { onSwitchPage(i); });
    }

    // 数据变化：刷新所有页面并清空旧路线（MapService 已重建图）
    connect(mapService_, &service::MapService::dataChanged, this, &MainWindow::onDataChanged);

    // 管理页请求 -> 服务层（服务层会再做权限检查）
    connect(placePage_, &PlaceManagerPage::requestAddPlace, this,
            [this](const Place& p, bool autoConnect) {
                // 新增地点要回填编号与自动连线说明，成功文案得自己拼
                int newId = 0;
                service::MapService::AutoConnectSummary summary;
                if (!runWriteOp(QStringLiteral("新增失败"), QString(),
                                QStringLiteral("新增地点失败"), [&](QString* e) {
                                    return mapService_->addPlace(p, &newId, e, autoConnect,
                                                                 &summary);
                                })) {
                    return;
                }
                QString msg = QStringLiteral("新增地点成功（编号 %1）").arg(newId);
                if (!summary.text.isEmpty()) msg += QStringLiteral("；") + summary.text;
                showStatus(msg);
            });
    connect(placePage_, &PlaceManagerPage::requestUpdatePlace, this,
            [this](const Place& p) {
                runWriteOp(QStringLiteral("修改失败"), QStringLiteral("修改地点成功"),
                           QStringLiteral("修改地点失败"),
                           [&](QString* e) { return mapService_->updatePlace(p, e); });
            });
    connect(placePage_, &PlaceManagerPage::requestDeletePlace, this,
            [this](int placeId) {
                runWriteOp(QStringLiteral("删除失败"),
                           QStringLiteral("删除地点及关联道路成功"),
                           QStringLiteral("删除地点失败"),
                           [&](QString* e) { return mapService_->deletePlace(placeId, e); });
            });
    connect(roadPage_, &RoadManagerPage::requestAddRoad, this, [this](const Road& r) {
        // 与新增地点同理：编号要等写库成功才知道，成功文案得在自己拼
        int newId = 0;
        if (!runWriteOp(QStringLiteral("新增失败"), QString(),
                        QStringLiteral("新增道路失败"),
                        [&](QString* e) { return mapService_->addRoad(r, &newId, e); })) {
            return;
        }
        showStatus(QStringLiteral("新增道路成功（编号 %1）").arg(newId));
    });
    connect(roadPage_, &RoadManagerPage::requestUpdateRoad, this, [this](const Road& r) {
        runWriteOp(QStringLiteral("修改失败"), QStringLiteral("修改道路成功"),
                   QStringLiteral("修改道路失败"),
                   [&](QString* e) { return mapService_->updateRoad(r, e); });
    });
    connect(roadPage_, &RoadManagerPage::requestDeleteRoad, this, [this](int roadId) {
        runWriteOp(QStringLiteral("删除失败"), QStringLiteral("删除道路成功"),
                   QStringLiteral("删除道路失败"),
                   [&](QString* e) { return mapService_->deleteRoad(roadId, e); });
    });

    // 页面状态消息 -> 状态栏（签名一致，直接连成员函数即可，不用包 lambda）
    connect(mapPage_, &MapPage::statusMessage, this, &MainWindow::showStatus);
    connect(placePage_, &PlaceManagerPage::statusMessage, this, &MainWindow::showStatus);
    connect(roadPage_, &RoadManagerPage::statusMessage, this, &MainWindow::showStatus);

    // 注入路线求解函数（算法在 MapService/graph 模块，不在按钮函数中）
    mapPage_->setRouteSolver(
        [this](int s, int e) { return mapService_->queryRoute(s, e); });

    reloadAllData();
    applyAuthState();
    onSwitchPage(0);
}

void MainWindow::buildPages() {
    mapPage_ = new MapPage(this);
    placePage_ = new PlaceManagerPage(this);
    roadPage_ = new RoadManagerPage(this);
    stack_->addWidget(mapPage_);    // 0
    stack_->addWidget(placePage_);  // 1
    stack_->addWidget(roadPage_);   // 2
}

void MainWindow::applyAuthState() {
    const bool admin = authService_->isAdmin();
    if (admin) {
        authLabel_->setText(QStringLiteral("当前身份：管理员（%1）").arg(authService_->currentUser()));
        loginBtn_->hide();
        logoutBtn_->show();
    } else {
        authLabel_->setText(QStringLiteral("当前身份：游客（可浏览地图与查询路线，不能修改数据）"));
        loginBtn_->show();
        logoutBtn_->hide();
    }
    placePage_->setAdminMode(admin);
    roadPage_->setAdminMode(admin);

    // 游客状态管理页不可进入
    if (!admin && stack_->currentIndex() != 0) {
        onSwitchPage(0);
    }
    pageBtns_[1]->setEnabled(admin);
    pageBtns_[2]->setEnabled(admin);
}

void MainWindow::reloadAllData() {
    const MapData& data = mapService_->data();
    mapPage_->refresh(data);
    placePage_->refresh(data);
    roadPage_->refresh(data);
}

bool MainWindow::runWriteOp(const QString& failTitle, const QString& okText,
                             const QString& failText, const std::function<bool(QString*)>& op) {
    QString err;
    if (!op(&err)) {
        QMessageBox::critical(this, failTitle, err);
        showStatus(failText);
        return false;
    }
    if (!okText.isEmpty()) showStatus(okText);
    return true;
}

void MainWindow::onDataChanged() {
    reloadAllData();  // MapService::dataChanged 时图已重建，路线已被 MapPage 清空
}

void MainWindow::onSwitchPage(int index) {
    if ((index == 1 || index == 2) && !authService_->isAdmin()) {
        showStatus(QStringLiteral("管理页面仅管理员可用，请先登录。"));
        return;  // 界面引导之外再拦一层
    }
    stack_->setCurrentIndex(index);
    for (int i = 0; i < 3; ++i) {
        pageBtns_[i]->setChecked(i == index);
    }
}

void MainWindow::onLoginClicked() {
    LoginDialog dlg(this);
    while (dlg.exec() == QDialog::Accepted) {
        QString err;
        if (authService_->login(dlg.username(), dlg.password(), &err)) {
            applyAuthState();
            showStatus(QStringLiteral("登录成功，已启用管理功能"));
            return;
        }
        dlg.showError(err);  // 空输入/账号或密码错误：留在对话框重试
    }
}

void MainWindow::onLogoutClicked() {
    authService_->logout();
    applyAuthState();
    showStatus(QStringLiteral("已退出登录，恢复游客身份"));
}

void MainWindow::showStatus(const QString& text) {
    // 按语义分色：失败/权限/拒绝类红、成功绿、其余信息灰
    static const QRegularExpression kFail(
        QStringLiteral("失败|不足|请先|错误|无法|拒绝"));
    const QString color = kFail.match(text).hasMatch() ? QStringLiteral("#DC2626")
                          : text.contains(QStringLiteral("成功"))
                              ? QStringLiteral("#16A34A")
                              : QStringLiteral("#5B6B7C");
    statusLabel_->setStyleSheet(QStringLiteral("color:%1;").arg(color));
    statusLabel_->setText(text);
}

} // namespace ui