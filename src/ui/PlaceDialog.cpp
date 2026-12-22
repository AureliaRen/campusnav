#include "PlaceDialog.h"

#include "PlacePickerDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include <cmath>

namespace ui {

PlaceDialog::PlaceDialog(Mode mode, const Place& original, const MapData& data,
                         QWidget* parent)
    : QDialog(parent), mode_(mode), original_(original), data_(data) {
    const bool isEdit = (mode_ == Edit);
    setWindowTitle(isEdit ? QStringLiteral("修改地点") : QStringLiteral("新增地点"));
    setModal(true);
    setMinimumWidth(380);

    auto* form = new QFormLayout;

    // 编号：系统生成，编辑时只读展示
    idLabel_ = new QLabel(isEdit ? QString::number(original_.id)
                                 : QStringLiteral("保存时由系统生成"), this);
    form->addRow(QStringLiteral("地点编号："), idLabel_);

    nameEdit_ = new QLineEdit(original_.name, this);
    nameEdit_->setPlaceholderText(QStringLiteral("例如：主教学楼"));
    form->addRow(QStringLiteral("※ 名称："), nameEdit_);

    campusCombo_ = new QComboBox(this);
    campusCombo_->addItems(Campus::kAll);
    if (!original_.campus.isEmpty()) {
        campusCombo_->setCurrentText(original_.campus);
    }
    form->addRow(QStringLiteral("※ 校区："), campusCombo_);

    categoryCombo_ = new QComboBox(this);
    categoryCombo_->addItems(PlaceCategory::kAll);
    if (!original_.category.isEmpty()) {
        categoryCombo_->setCurrentText(original_.category);
    }
    form->addRow(QStringLiteral("※ 类别："), categoryCombo_);

    descEdit_ = new QPlainTextEdit(original_.description, this);
    descEdit_->setPlaceholderText(QStringLiteral("选填，200 字以内"));
    descEdit_->setFixedHeight(64);
    form->addRow(QStringLiteral("简介："), descEdit_);

    xSpin_ = new QDoubleSpinBox(this);
    xSpin_->setRange(0.0, 1000.0);
    xSpin_->setDecimals(1);   // 真实投影坐标带一位小数（如 821.9），取整会丢精度
    xSpin_->setValue(original_.posX);
    form->addRow(QStringLiteral("※ 坐标 X（0~1000）："), xSpin_);

    ySpin_ = new QDoubleSpinBox(this);
    ySpin_->setRange(0.0, 700.0);
    ySpin_->setDecimals(1);
    ySpin_->setValue(original_.posY);
    form->addRow(QStringLiteral("※ 坐标 Y（0~700）："), ySpin_);

    // 在地图上取点：弹一个内嵌地图的对话框，点哪儿就填哪儿（课程 3.3 的可视化补充）
    pickBtn_ = new QPushButton(QStringLiteral("在地图上取点…"), this);
    pickBtn_->setToolTip(QStringLiteral("打开当前校区的地图，左键点一下即可把该点坐标填进 X / Y"));
    form->addRow(QString(), pickBtn_);

    // 保存后沿校园步道自动铺 2~3 条带折点的道路，让新地点立刻能查路线。
    // 需要先导入 sql/path_network.sql；没有路网时勾了也只会回到「暂无可达路线」。
    autoConnectBox_ = new QCheckBox(QStringLiteral("保存后自动连入路网（推荐）"), this);
    autoConnectBox_->setChecked(!isEdit);   // 新增默认勾上；编辑不重铺，避免打乱既有路网
    autoConnectBox_->setEnabled(!isEdit);
    autoConnectBox_->setToolTip(QStringLiteral(
        "沿校园真实步道给新地点铺 2~3 条道路（含折点与真实米数），保存后即可查询路线。\n"
        "取消勾选则新地点不与任何道路相连，需要到「道路管理」手工新建道路。"));
    form->addRow(QStringLiteral("路网："), autoConnectBox_);

    auto* errLabel = new QLabel(this);
    errLabel->setObjectName(QStringLiteral("errorLabel"));
    errLabel->setWordWrap(true);
    errLabel->hide();

    auto* buttons = new QDialogButtonBox(this);
    QPushButton* ok = buttons->addButton(QStringLiteral("保存"), QDialogButtonBox::AcceptRole);
    buttons->addButton(QStringLiteral("取消"), QDialogButtonBox::RejectRole);
    ok->setObjectName(QStringLiteral("primaryButton"));

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(errLabel);
    layout->addWidget(buttons);

    // 取点：打开只读地图（按当前所选校区绘制），确定后回填两个坐标框
    connect(pickBtn_, &QPushButton::clicked, this, [this]() {
        const QPointF cur(xSpin_->value(), ySpin_->value());
        PlacePickerDialog picker(data_, campusCombo_->currentText(), cur, this);
        if (picker.exec() == QDialog::Accepted && picker.hasPick()) {
            const QPointF p = picker.pickedPos();
            // 保留一位小数：取点位置本身带亚像素精度，直接取整会让点跳半格
            xSpin_->setValue(std::round(p.x() * 10.0) / 10.0);
            ySpin_->setValue(std::round(p.y() * 10.0) / 10.0);
        }
    });

    connect(buttons, &QDialogButtonBox::accepted, this, [this, errLabel]() {
        // 表单级校验：具体字段 + 具体原因
        if (nameEdit_->text().trimmed().isEmpty()) {
            errLabel->setText(QStringLiteral("「名称」为必填项，请填写地点名称"));
            errLabel->show();
            nameEdit_->setFocus();
            return;
        }
        if (nameEdit_->text().trimmed().size() > 50) {
            errLabel->setText(QStringLiteral("「名称」长度不能超过 50 个字符"));
            errLabel->show();
            return;
        }
        if (descEdit_->toPlainText().size() > 200) {
            errLabel->setText(QStringLiteral("「简介」长度不能超过 200 个字符"));
            errLabel->show();
            return;
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

bool PlaceDialog::autoConnect() const {
    return autoConnectBox_ && autoConnectBox_->isChecked();
}

Place PlaceDialog::place() const {
    Place p = original_;
    p.name = nameEdit_->text().trimmed();
    p.campus = campusCombo_->currentText();
    p.category = categoryCombo_->currentText();
    p.description = descEdit_->toPlainText().trimmed();
    p.posX = xSpin_->value();
    p.posY = ySpin_->value();
    return p;
}

} // namespace ui