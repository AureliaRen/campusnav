#pragma once
// PlaceDialog.h —— 地点新增/编辑对话框
//
// 必填项用红色 ※ 标注；校验失败时提示具体字段和原因。

#include "model/MapData.h"
#include "model/Place.h"

#include <QDialog>

class QComboBox;
class QDoubleSpinBox;
class QLineEdit;
class QPlainTextEdit;
class QLabel;
class QCheckBox;
class QPushButton;

namespace ui {

class PlaceDialog : public QDialog {
    Q_OBJECT
public:
    enum Mode { Add, Edit };

    // mode: Add 或 Edit；编辑时传入原地点（编号只读展示，不可修改）。
    // data 供「在地图上取点」绘制底图（按所选校区过滤），不持有它的引用。
    PlaceDialog(Mode mode, const Place& original, const MapData& data,
                QWidget* parent = nullptr);

    Place place() const;

    // 是否「保存后沿校园步道自动连入路网」（仅新增时有意义）
    bool autoConnect() const;

private:
    Mode mode_;
    Place original_;

    QLabel* idLabel_;
    QLineEdit* nameEdit_;
    QComboBox* campusCombo_;
    QComboBox* categoryCombo_;
    QPlainTextEdit* descEdit_;
    QDoubleSpinBox* xSpin_;
    QDoubleSpinBox* ySpin_;
    QPushButton* pickBtn_;   // 在地图上取点
    QCheckBox* autoConnectBox_;  // 保存后自动连入路网（默认勾选，仅新增）
    MapData data_;           // 快照：取点对话框绘制底图用
};

} // namespace ui