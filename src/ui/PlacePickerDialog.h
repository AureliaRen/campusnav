#pragma once
// PlacePickerDialog.h —— 在地图上点选坐标（课程 3.3 坐标输入的可视化补充）
//
// 用法：新增/编辑地点时点「在地图上取点」，弹出本对话框，
// 内嵌一个只读的 MapView（按当前校区绘制），左键点空白处即取该点坐标；
// 画布外点击忽略，拖动平移不算取点。确定后由调用方填入 X / Y。

#include "model/MapData.h"

#include <QDialog>
#include <QPointF>

class QLabel;

namespace ui {

class MapView;

class PlacePickerDialog : public QDialog {
    Q_OBJECT
public:
    // data 为全量数据，内部按 campus 过滤后绘制；initialPos 有效则先摆一个标记
    PlacePickerDialog(const MapData& data, const QString& campus, const QPointF& initialPos,
                      QWidget* parent = nullptr);

    QPointF pickedPos() const { return picked_; }
    bool hasPick() const { return hasPick_; }

private:
    MapView* view_;
    QLabel* hintLabel_;
    QLabel* coordLabel_;
    QPointF picked_;
    bool hasPick_ = false;
};

} // namespace ui
