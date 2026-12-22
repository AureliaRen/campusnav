#include "AuthService.h"

#include "util/PasswordHasher.h"
#include "repository/AccountRepository.h"

namespace service {

bool AuthService::login(const QString& username, const QString& password, QString* err) {
    // 判空与查库必须用同一个串：原来判空用 trimmed()、查库用原串，
    // 用户名带首尾空格时会一路走到「账号或密码错误」，提示和真实原因对不上。
    const QString user = username.trimmed();
    if (user.isEmpty() || password.isEmpty()) {
        if (err) *err = QStringLiteral("账号和密码不能为空");
        return false;
    }

    QString storedHash;
    QString dbErr;
    if (!accounts_->passwordHashOf(user, &storedHash, &dbErr)) {
        if (!dbErr.isEmpty()) {
            if (err) *err = dbErr;  // 数据库查询本身失败：如实报错
            return false;
        }
        if (err) *err = QStringLiteral("账号或密码错误");
        return false;
    }

    if (!PasswordHasher::verifyPassword(password, storedHash)) {
        if (err) *err = QStringLiteral("账号或密码错误");
        return false;
    }

    isAdmin_ = true;
    currentUser_ = user;
    return true;
}

void AuthService::logout() {
    isAdmin_ = false;
    currentUser_.clear();
}


} // namespace service