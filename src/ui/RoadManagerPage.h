#pragma once
// RoadManagerPage.h —— 道路管理页（仅管理员可操作）

#include "model/MapData.h"

#include <QWidget>

class QPushButton;
class QTableWidget;

namespace ui {

class RoadManagerPage : public QWidget {
    Q_OBJECT
public:
    explicit RoadManagerPage(QWidget* parent = nullptr);

    void refresh(const MapData& data);
    void setAdminMode(bool admin);

signals:
    void statusMessage(const QString& text);
    void requestAddRoad(const Road& r);
    void requestUpdateRoad(const Road& r);
    void requestDeleteRoad(int roadId);

private slots:
    void onAdd();
    void onEdit();
    void onDelete();

private:
    const Road* selectedRoad() const;
    void reloadTable();

    MapData data_;
    bool adminMode_ = false;  // 双击编辑路径不经过禁用按钮，需自行记录身份
    QTableWidget* table_;
    QPushButton* addBtn_;
    QPushButton* editBtn_;
    QPushButton* deleteBtn_;
};

} // namespace ui
