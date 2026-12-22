#include "Config.h"

#include <QCoreApplication>
#include <QFile>
#include <QSettings>

namespace Config {

static QString locateIni(QString* usedPath) {
    const QString name = QStringLiteral("config/db_config.ini");
    const QStringList candidates = {
        QCoreApplication::applicationDirPath() + QLatin1Char('/') + name,
        // exe 在 build/ 下时，配置位于上一级项目根（覆盖直接双击 exe 的场景）
        QCoreApplication::applicationDirPath() + QStringLiteral("/../") + name,
        name,  // 当前工作目录（便于开发期从项目根运行）
    };
    for (const QString& path : candidates) {
        if (QFile::exists(path)) {
            if (usedPath) *usedPath = path;
            return path;
        }
    }
    return QString();
}

bool loadDbConfig(DbConfig* out, QString* err) {
    QString usedPath;
    const QString path = locateIni(&usedPath);
    if (path.isEmpty()) {
        if (err) {
            *err = QStringLiteral(
                "未找到数据库配置文件 config/db_config.ini。\n"
                "请复制 config/db_config.ini.example 为 config/db_config.ini，"
                "并填入本机 MySQL 的地址、端口、库名、账号和密码。");
        }
        return false;
    }

    QSettings ini(path, QSettings::IniFormat);
    out->host = ini.value(QStringLiteral("database/host"), out->host).toString();
    bool portOk = false;
    out->port = ini.value(QStringLiteral("database/port"), out->port).toInt(&portOk);
    if (!portOk || out->port <= 0 || out->port > 65535) {
        if (err) {
            *err = QStringLiteral("配置文件 %1 的 database/port 不是合法端口号（1~65535）。")
                       .arg(usedPath);
        }
        return false;
    }
    out->dbName = ini.value(QStringLiteral("database/name"), out->dbName).toString();
    out->user = ini.value(QStringLiteral("database/user")).toString();
    out->password = ini.value(QStringLiteral("database/password")).toString();
    out->connectOptions = ini.value(QStringLiteral("database/options")).toString();

    if (!out->isValid()) {
        if (err) {
            *err = QStringLiteral("配置文件 %1 缺少 database/user 项，请检查填写。").arg(usedPath);
        }
        return false;
    }
    return true;
}

} // namespace Config
