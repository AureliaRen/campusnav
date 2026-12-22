#pragma once
// Database.h —— MySQL 连接管理
//
// 职责：读取配置、建立 QMYSQL 连接、提供连接状态查询。
// 数据库不可达、驱动不可用、配置错误分别给出可理解提示，不假报成功。

#include "util/Config.h"

#include <QSqlDatabase>
#include <QString>

namespace repository {

class Database {
public:
    // 建立连接。失败返回 false 并给出中文错误说明（区分驱动缺失/配置缺失/连接失败）。
    bool open(QString* err);

    // 连接是否处于打开状态
    bool isOpen() const;

    // 当前连接句柄（各仓库类使用）
    QSqlDatabase handle() const;

    // 使用的驱动与配置摘要（用于状态栏显示，不含密码）
    QString describe() const;

private:
    DbConfig config_;
    bool opened_ = false;
};


} // namespace repository