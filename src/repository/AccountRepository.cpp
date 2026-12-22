#include "AccountRepository.h"

#include <QSqlError>
#include <QSqlQuery>

namespace repository {

bool AccountRepository::passwordHashOf(const QString& username,
                                       QString* hashOut, QString* err) {
    QSqlQuery q(db_);
    q.prepare(QStringLiteral("SELECT password_hash FROM admin_user WHERE username = ?"));
    q.addBindValue(username);
    if (!q.exec()) {
        if (err) {
            *err = QStringLiteral("查询账号失败：") + q.lastError().text();
        }
        return false;
    }
    if (!q.next()) {
        return false;  // 用户不存在（与密码错误同样提示，不泄露账号是否存在）
    }
    *hashOut = q.value(0).toString();
    return true;
}


} // namespace repository