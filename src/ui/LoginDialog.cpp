#include "LoginDialog.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace ui {

LoginDialog::LoginDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(QStringLiteral("管理员登录"));
    setModal(true);
    setMinimumWidth(340);

    auto* form = new QFormLayout;
    userEdit_ = new QLineEdit(this);
    userEdit_->setPlaceholderText(QStringLiteral("管理员账号"));
    passEdit_ = new QLineEdit(this);
    passEdit_->setPlaceholderText(QStringLiteral("密码"));
    passEdit_->setEchoMode(QLineEdit::Password);  // 密码掩码显示
    form->addRow(QStringLiteral("账号："), userEdit_);
    form->addRow(QStringLiteral("密码："), passEdit_);

    errLabel_ = new QLabel(this);
    errLabel_->setObjectName(QStringLiteral("errorLabel"));
    errLabel_->setWordWrap(true);
    errLabel_->hide();

    auto* buttons = new QDialogButtonBox(this);
    QPushButton* ok = buttons->addButton(QStringLiteral("登录"), QDialogButtonBox::AcceptRole);
    buttons->addButton(QStringLiteral("取消"), QDialogButtonBox::RejectRole);
    ok->setObjectName(QStringLiteral("primaryButton"));
    ok->setDefault(true);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(errLabel_);
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

QString LoginDialog::username() const {
    return userEdit_->text().trimmed();
}

QString LoginDialog::password() const {
    return passEdit_->text();
}

void LoginDialog::showError(const QString& text) {
    errLabel_->setText(text);
    errLabel_->show();
}

} // namespace ui
