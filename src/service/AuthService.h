#pragma once
// AuthService.h —— 登录身份管理（游客 / 管理员两种状态）
//
// 课程要求：权限检查不能只靠隐藏按钮，执行数据修改前也要检查身份。
// 因此服务层持有本对象，所有写操作入口先经这里确认。

#include <QString>

namespace repository {
class AccountRepository;
}

namespace service {

class AuthService {
public:
    explicit AuthService(repository::AccountRepository* accounts) : accounts_(accounts) {}

    bool isAdmin() const { return isAdmin_; }
    QString currentUser() const { return currentUser_; }

    // 登录：成功返回 true 并进入管理员状态。
    // 用户不存在、密码错误、输入为空统一返回 false，err 给出提示
    // （账号或密码错误不区分，避免暴露账号是否存在）。
    bool login(const QString& username, const QString& password, QString* err);

    // 退出登录，恢复游客状态
    void logout();

private:
    repository::AccountRepository* accounts_;
    bool isAdmin_ = false;
    QString currentUser_;
};


} // namespace service