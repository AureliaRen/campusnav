#pragma once
// MainWindow.h —— 主窗口：顶部标题栏 + 页面切换 + 状态栏
//
// 页面：0 校园地图与路线查询（游客可用）｜ 1 地点管理 ｜ 2 道路管理（管理员）
// 顶部：系统名称、当前身份、登录/退出按钮、页面切换按钮。

#include "model/MapData.h"

#include <QMainWindow>

#include <functional>

class QLabel;
class QPushButton;
class QStackedWidget;

namespace service {
class MapService;
class AuthService;
}

namespace ui {

class MapPage;
class PlaceManagerPage;
class RoadManagerPage;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(service::MapService* mapService, service::AuthService* authService,
               QWidget* parent = nullptr);

    // 状态栏消息统一入口（按语义分色；main.cpp 启动摘要也走这里）
    void showStatus(const QString& text);

private slots:
    void onLoginClicked();
    void onLogoutClicked();
    void onSwitchPage(int index);
    void onDataChanged();

private:
    void buildPages();
    void applyAuthState();
    void reloadAllData();

    // 写操作统一外壳：调用服务层 -> 成功刷状态栏 / 失败弹错误框并刷失败文案。
    // 六个管理动作（增删改地点、增删改道路）原本各写一份同构 lambda，
    // 成功文案、失败标题、失败文案三处手写共 62 行。
    // okText 传空表示「成功后由调用方自己拼文案」（新增地点要带编号与自动连线说明）。
    bool runWriteOp(const QString& failTitle, const QString& okText, const QString& failText,
                    const std::function<bool(QString*)>& op);

    service::MapService* mapService_;
    service::AuthService* authService_;

    QLabel* titleLabel_;
    QLabel* authLabel_;
    QLabel* statusLabel_ = nullptr;  // 状态栏消息（按语义分色）
    QPushButton* pageBtns_[3];
    QPushButton* loginBtn_;
    QPushButton* logoutBtn_;
    QStackedWidget* stack_;
    MapPage* mapPage_;
    PlaceManagerPage* placePage_;
    RoadManagerPage* roadPage_;
};

} // namespace ui
