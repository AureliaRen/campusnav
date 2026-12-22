#include "Database.h"

#include <QSqlDriver>
#include <QSqlError>

namespace repository {

namespace {
const QLatin1String kConnectionName("campus_nav_main");
}

bool Database::open(QString* err) {
    // 驱动可用性检查（Qt 官方安装包默认不含 QMYSQL，需按手册自行编译）
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QMYSQL"))) {
        if (err) {
            *err = QStringLiteral(
                "Qt SQL 驱动 QMYSQL 不可用。\n"
                "官方 Qt 安装包默认不带 QMYSQL 插件，请按《开发手册》第 4 节步骤，"
                "用 Qt 源码中的 sqldrivers 工程编译 mysql 插件，"
                "并把生成的 qsqlmysql.dll 复制到本程序目录下的 plugins\\sqldrivers\\ 文件夹。");
        }
        return false;
    }

    QString cfgErr;
    if (!Config::loadDbConfig(&config_, &cfgErr)) {
        if (err) *err = cfgErr;
        return false;
    }

    if (QSqlDatabase::contains(kConnectionName)) {
        QSqlDatabase::removeDatabase(kConnectionName);
    }
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QMYSQL"), kConnectionName);
    db.setHostName(config_.host);
    db.setPort(config_.port);
    db.setDatabaseName(config_.dbName);
    db.setUserName(config_.user);
    db.setPassword(config_.password);
    // CLIENT_FOUND_ROWS：让 mysql_affected_rows() 返回「匹配行数」而不是「实际改变行数」。
    // 少了它，UPDATE 一条内容没变动的记录会返回 0，被 Repository 误判成「目标不存在」——
    // 打开编辑对话框什么都不改直接保存就会弹出「目标地点不存在（0 行受影响）」。
    QString opts = QStringLiteral("CLIENT_FOUND_ROWS");
    if (!config_.connectOptions.isEmpty()) {
        opts += QLatin1Char(';') + config_.connectOptions;
    }
    db.setConnectOptions(opts);

    if (!db.open()) {
        opened_ = false;
        if (err) {
            *err = QStringLiteral("数据库连接失败：%1\n请确认 MySQL 服务已启动、"
                                  "config/db_config.ini 中的地址/端口/库名/账号/密码正确。")
                       .arg(db.lastError().text());
        }
        return false;
    }

    opened_ = true;
    return true;
}

bool Database::isOpen() const {
    if (!opened_) return false;
    const QSqlDatabase db = handle();
    return db.isValid() && db.isOpen();
}

QSqlDatabase Database::handle() const {
    return QSqlDatabase::database(kConnectionName, true);
}

QString Database::describe() const {
    return QStringLiteral("MySQL %1@%2:%3/%4")
        .arg(config_.user, config_.host)
        .arg(config_.port)
        .arg(config_.dbName);
}


} // namespace repository