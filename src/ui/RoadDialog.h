#pragma once
// RoadDialog.h —— 道路新增/编辑对话框
//
// 长度预填：新增时按两端地点的画布距离 × 米/像素比例尺 × 步行绕行系数 自动估算，
// 用户仍可手改（课程要求「长度使用数据库中保存的数值」，这里只是省掉手算）。

#include "model/Place.h"
#include "model/Road.h"

#include <QDialog>

class QComboBox;
class QSpinBox;
class QLabel;

namespace ui {

class RoadDialog : public QDialog {
    Q_OBJECT
public:
    enum Mode { Add, Edit };

    // places 供端点下拉框使用；编辑时传原道路
    RoadDialog(Mode mode, const Road& original, const QVector<Place>& places,
               QWidget* parent = nullptr);

    Road road() const;

private:
    QString campusOf(int placeId) const;  // 端点所属校区（跨校区校验用）
    const Place* placeOf(int placeId) const;
    // 两端地点的画布距离按校区比例尺折算成米（含 1.25 步行绕行系数），0 表示算不出
    int estimateLengthM(int placeAId, int placeBId) const;
    void refreshEstimate();  // 端点变化时刷新长度（用户手改过就不再覆盖）

    Mode mode_;
    Road original_;
    QVector<Place> places_;  // 端点名按 id 回查，避免解析显示文本

    QLabel* idLabel_;
    QComboBox* aCombo_;
    QComboBox* bCombo_;
    QSpinBox* lengthSpin_;
    QLabel* estimateLabel_;
    bool lengthEdited_ = false;  // 用户手改过长度就停止自动覆盖
    int lastEstimate_ = 0;
};

} // namespace ui