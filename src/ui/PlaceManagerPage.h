#pragma once
// PlaceManagerPage.h —— 地点管理页（仅管理员可操作）
//
// 按钮置灰只是界面引导；真正的权限检查在 MapService 中再次执行。

#include "model/MapData.h"

#include <QWidget>

class QLineEdit;
class QPushButton;
class QTableWidget;

namespace ui {

class PlaceManagerPage : public QWidget {
    Q_OBJECT
public:
    explicit PlaceManagerPage(QWidget* parent = nullptr);

    void refresh(const MapData& data);
    void setAdminMode(bool admin);  // 控制操作按钮可用性

signals:
    void statusMessage(const QString& text);
    void requestAddPlace(const Place& p, bool autoConnect);  // 请求宿主调用服务层
    void requestUpdatePlace(const Place& p);
    void requestDeletePlace(int placeId);

private slots:
    void onAdd();
    void onEdit();
    void onDelete();
    void onFilterChanged(const QString& text);

private:
    const Place* selectedPlace() const;
    void reloadTable(const QString& filter);

    MapData data_;
    QString currentFilter_;
    bool adminMode_ = false;  // 双击编辑路径不经过禁用按钮，需自行记录身份

    QTableWidget* table_;
    QLineEdit* filterEdit_;
    QPushButton* addBtn_;
    QPushButton* editBtn_;
    QPushButton* deleteBtn_;
};

} // namespace ui
