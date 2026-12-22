#include "PlacePickerDialog.h"

#include "MapView.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include <cmath>

namespace ui {

PlacePickerDialog::PlacePickerDialog(const MapData& data, const QString& campus,
                                     const QPointF& initialPos, QWidget* parent)
    : QDialog(parent) {
    setWindowTitle(QStringLiteral("在地图上取点"));
    setModal(true);
    resize(900, 640);

    hintLabel_ = new QLabel(QStringLiteral(
        "左键点击地图空白处取该点坐标（拖动是平移，不算取点）；画布外的点会被忽略。"),
        this);
    hintLabel_->setObjectName(QStringLiteral("hintLabel"));
    hintLabel_->setWordWrap(true);

    // 只画当前校区：取出来的坐标要落到同一张画布上，跨校区没有意义
    view_ = new MapView(this);
    view_->rebuild(campus.isEmpty() ? data : data.filteredByCampus(campus));
    view_->setPickMode(true);

    coordLabel_ = new QLabel(this);
    coordLabel_->setWordWrap(true);

    auto* buttons = new QDialogButtonBox(this);
    QPushButton* ok = buttons->addButton(QStringLiteral("就用这个点"),
                                        QDialogButtonBox::AcceptRole);
    buttons->addButton(QStringLiteral("取消"), QDialogButtonBox::RejectRole);
    ok->setObjectName(QStringLiteral("primaryButton"));

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(hintLabel_);
    layout->addWidget(view_, 1);
    layout->addWidget(coordLabel_);
    layout->addWidget(buttons);

    connect(view_, &MapView::sceneClicked, this, [this](const QPointF& p) {
        picked_ = p;
        hasPick_ = true;
        coordLabel_->setText(QStringLiteral("已取点：X = %1，Y = %2")
                                 .arg(std::round(p.x() * 10.0) / 10.0, 0, 'f', 1)
                                 .arg(std::round(p.y() * 10.0) / 10.0, 0, 'f', 1));
    });

    // 编辑已有地点时，先把原坐标摆个标记，方便对照挪动
    if (initialPos.x() > 0 || initialPos.y() > 0) {
        view_->showPickMarker(initialPos);
        coordLabel_->setText(QStringLiteral("当前位置：X = %1，Y = %2（点击地图可改）")
                                 .arg(initialPos.x(), 0, 'f', 1)
                                 .arg(initialPos.y(), 0, 'f', 1));
    } else {
        coordLabel_->setText(QStringLiteral("尚未取点"));
    }

    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        if (!hasPick_) {
            coordLabel_->setText(QStringLiteral("请先在地图上点一个位置（画布外的点无效）"));
            return;
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

} // namespace ui
