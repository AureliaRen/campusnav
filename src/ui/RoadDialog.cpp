#include "RoadDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QSpinBox>
#include <QPushButton>
#include <QVBoxLayout>

#include <cmath>

namespace ui {

namespace {
// 画布比例尺走 Campus::metersPerPixel（模型层单一真源，与自动连线共用一套数值）。
// 步行绕行系数 1.25：真实步行距离通常比直线长 20%~30%。
// 这里只用于「预填一个合理初值」，最终仍以库里存的为准。
constexpr double kWalkDetour = 1.25;
} // namespace

RoadDialog::RoadDialog(Mode mode, const Road& original, const QVector<Place>& places,
                       QWidget* parent)
    : QDialog(parent), mode_(mode), original_(original), places_(places) {
    const bool isEdit = (mode_ == Edit);
    setWindowTitle(isEdit ? QStringLiteral("修改道路") : QStringLiteral("新增道路"));
    setModal(true);
    setMinimumWidth(380);

    auto* form = new QFormLayout;

    idLabel_ = new QLabel(isEdit ? QString::number(original_.id)
                                 : QStringLiteral("保存时由系统生成"), this);
    form->addRow(QStringLiteral("道路编号："), idLabel_);

    // 端点下拉框按校区分组显示（两校区不能互连，跨校区选项在提交时被拒绝）
    auto makeCombo = [this, &places](int selectedId) {
        QComboBox* combo = new QComboBox(this);
        for (const QString& campus : Campus::kAll) {
            bool hasAny = false;
            for (const Place& pl : places) {
                if (pl.campus != campus) continue;
                combo->addItem(QStringLiteral("[%1] %2 ｜ %3").arg(campus, pl.name).arg(pl.id), pl.id);
                hasAny = true;
            }
            if (hasAny) {
                // 分组之间插分隔线，视觉上区隔各校区
                combo->insertSeparator(combo->count());
            }
        }
        for (const Place& pl : places) {
            if (!Campus::kAll.contains(pl.campus)) {
                combo->addItem(QStringLiteral("[%1] %2 ｜ %3").arg(pl.campus, pl.name).arg(pl.id), pl.id);
            }
        }
        int idx = combo->findData(selectedId);
        if (idx >= 0) combo->setCurrentIndex(idx);
        return combo;
    };

    aCombo_ = makeCombo(original_.placeAId);
    bCombo_ = makeCombo(original_.placeBId);
    form->addRow(QStringLiteral("※ 端点 A："), aCombo_);
    form->addRow(QStringLiteral("※ 端点 B："), bCombo_);

    lengthSpin_ = new QSpinBox(this);
    lengthSpin_->setRange(1, 100000);
    lengthSpin_->setSuffix(QStringLiteral(" 米"));
    lengthSpin_->setValue(original_.lengthM > 0 ? original_.lengthM : 100);
    form->addRow(QStringLiteral("※ 长度："), lengthSpin_);

    estimateLabel_ = new QLabel(this);
    estimateLabel_->setObjectName(QStringLiteral("hintLabel"));
    estimateLabel_->setWordWrap(true);
    estimateLabel_->hide();
    form->addRow(QString(), estimateLabel_);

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

    // 端点变化 → 重新估算长度；只有「用户没手改过」时才覆盖，避免抹掉手工录入的值
    connect(aCombo_, &QComboBox::currentIndexChanged, this, [this](int) { refreshEstimate(); });
    connect(bCombo_, &QComboBox::currentIndexChanged, this, [this](int) { refreshEstimate(); });
    connect(lengthSpin_, &QSpinBox::valueChanged, this, [this](int v) {
        if (v != lastEstimate_) lengthEdited_ = true;  // 与估算值不同 = 用户改过
    });
    if (!isEdit) refreshEstimate();  // 编辑时不覆盖库里的真实长度

    connect(buttons, &QDialogButtonBox::accepted, this, [this, errLabel]() {
        const int a = aCombo_->currentData().toInt();
        const int b = bCombo_->currentData().toInt();
        if (a == b) {
            errLabel->setText(QStringLiteral("「端点 A」与「端点 B」不能是同一个地点"));
            errLabel->show();
            return;
        }
        // 跨校区不能修路：先在这里给出具体提示，服务层还会再拦一次
        const QString campusA = campusOf(a);
        const QString campusB = campusOf(b);
        if (campusA != campusB) {
            errLabel->setText(QStringLiteral("「端点 A」属于%1校区，「端点 B」属于%2校区，"
                                            "两个校区道路网互不相连，不能跨校区修路")
                                  .arg(campusA, campusB));
            errLabel->show();
            return;
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

const Place* RoadDialog::placeOf(int placeId) const {
    for (const Place& pl : places_) {
        if (pl.id == placeId) return &pl;
    }
    return nullptr;
}

QString RoadDialog::campusOf(int placeId) const {
    const Place* pl = placeOf(placeId);
    return pl ? pl->campus : QString();
}

int RoadDialog::estimateLengthM(int placeAId, int placeBId) const {
    const Place* a = placeOf(placeAId);
    const Place* b = placeOf(placeBId);
    if (!a || !b || a->campus != b->campus) return 0;
    const double mpp = Campus::metersPerPixel(a->campus);
    const double px = std::hypot(b->posX - a->posX, b->posY - a->posY);
    return static_cast<int>(std::lround(px * mpp * kWalkDetour));
}

void RoadDialog::refreshEstimate() {
    const int est = estimateLengthM(aCombo_->currentData().toInt(), bCombo_->currentData().toInt());
    if (est <= 0) {
        estimateLabel_->hide();
        return;
    }
    const QString campus = campusOf(aCombo_->currentData().toInt());
    const double mpp = Campus::metersPerPixel(campus);
    estimateLabel_->setText(QStringLiteral("按画布距离估算：%1 米（%2 校区 1 px ≈ %3 m，含 %4 倍步行绕行系数）——"
                                          "可以直接用，也可以手改；以这里填的值为准。")
                                .arg(est)
                                .arg(campus)
                                .arg(mpp, 0, 'f', 2)
                                .arg(kWalkDetour, 0, 'f', 2));
    estimateLabel_->show();
    lastEstimate_ = est;
    if (!lengthEdited_) lengthSpin_->setValue(est);  // 用户没改过才覆盖
}

Road RoadDialog::road() const {
    Road r = original_;
    r.placeAId = aCombo_->currentData().toInt();
    r.placeBId = bCombo_->currentData().toInt();
    r.lengthM = lengthSpin_->value();
    // 端点名按 id 回查（显示文本解析会被名称中偶含的「｜」截断）
    for (const Place& pl : places_) {
        if (pl.id == r.placeAId) r.nameA = pl.name;
        if (pl.id == r.placeBId) r.nameB = pl.name;
    }
    return r;
}

} // namespace ui