// main.cpp —— 程序入口：加载样式 -> 连接数据库 -> 加载数据 -> 显示主窗口

#include "repository/AccountRepository.h"
#include "repository/Database.h"
#include "service/AuthService.h"
#include "service/MapService.h"
#include "ui/MainWindow.h"

#include <QApplication>
#include <QFile>
#include <QMessageBox>
#include <QIcon>
#include <QString>

namespace {
void applyStyleSheet(QApplication& app) {
    QFile qss(QStringLiteral(":/resources/style.qss"));
    if (qss.open(QIODevice::ReadOnly | QIODevice::Text)) {
        app.setStyleSheet(QString::fromUtf8(qss.readAll()));
    }
}
} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("CampusNav"));
    QApplication::setOrganizationName(QStringLiteral("CampusNav"));
    app.setWindowIcon(QIcon(QStringLiteral(":/resources/icon.png")));
    applyStyleSheet(app);

    // 1) 数据库连接：任何失败都以明确提示结束，不假报成功
    repository::Database db;
    QString err;
    if (!db.open(&err)) {
        QMessageBox::critical(nullptr, QStringLiteral("数据库连接失败"), err);
        return 1;
    }

    // 2) 业务服务装配（仓库在服务内部构造）
    repository::AccountRepository accounts(db.handle());
    service::AuthService authService(&accounts);
    service::MapService mapService(&db, &authService);

    if (!mapService.loadAll(&err)) {
        QMessageBox::critical(nullptr, QStringLiteral("数据加载失败"), err);
        return 1;
    }

    // 3) 主窗口（连接摘要走统一状态栏入口，避免与后续消息重叠）
    ui::MainWindow w(&mapService, &authService);
    w.showStatus(
        QStringLiteral("已连接 %1 ｜ 地点 %2 个，道路 %3 条")
            .arg(db.describe())
            .arg(mapService.data().places.size())
            .arg(mapService.data().roads.size()));
    w.show();
    return app.exec();
}
