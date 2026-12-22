#pragma once
// AccountRepository.h —— 管理员账号数据访问

#include <QSqlDatabase>
#include <QString>

namespace repository {

class AccountRepository {
public:
    explicit AccountRepository(QSqlDatabase db) : db_(std::move(db)) {}

    // 按用户名取密码哈希（pbkdf2$iter$salt$key 格式）；不存在返回 false
    bool passwordHashOf(const QString& username, QString* hashOut, QString* err);

private:
    QSqlDatabase db_;
};


} // namespace repository