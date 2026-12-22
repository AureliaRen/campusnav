#pragma once
// Config.h —— 数据库连接配置读取
//
// 课程要求：数据库连接参数通过配置管理，源码中不出现真实密码。
// 程序启动时按以下顺序查找 config/db_config.ini：
//   1) 可执行文件同目录下；
//   2) 当前工作目录下。
// 仓库内只提交 db_config.ini.example 样例，用户复制后填入真实参数。

#include <QString>

struct DbConfig {
    QString host = QStringLiteral("127.0.0.1");
    int port = 3306;
    QString dbName = QStringLiteral("campus_nav");
    QString user;
    QString password;
    QString connectOptions;  // 预留：QSqlDatabase 连接选项（如字符集）

    bool isValid() const { return !user.isEmpty(); }
};

namespace Config {
// 读取配置文件；找不到文件时返回 false 并给出 err 提示
bool loadDbConfig(DbConfig* out, QString* err);
}
