#pragma once
// LoginDialog.h —— 管理员登录对话框

#include <QDialog>

class QLineEdit;
class QLabel;

namespace ui {

class LoginDialog : public QDialog {
    Q_OBJECT
public:
    explicit LoginDialog(QWidget* parent = nullptr);

    QString username() const;
    QString password() const;

    // 在对话框底部显示错误提示
    void showError(const QString& text);

private:
    QLineEdit* userEdit_;
    QLineEdit* passEdit_;
    QLabel* errLabel_;
};

} // namespace ui
