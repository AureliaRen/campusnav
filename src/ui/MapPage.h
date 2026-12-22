#pragma once
// MapPage.h —— 校园地图与路线查询页（游客可用）
//
// 左侧操作区：校区切换、地点搜索、起终点选择、路线查询与结果；
// 中央：MapView 示意地图；右侧：图例。
// 路线计算函数由 MainWindow 注入（来自 MapService），本页只负责交互与展示。

#include "graph/Dijkstra.h"
#include "model/MapData.h"

#include <QWidget>

#include <functional>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

namespace ui {

class MapView;

class MapPage : public QWidget {
    Q_OBJECT
public:
    explicit MapPage(QWidget* parent = nullptr);

    // 注入路线求解函数（由 MainWindow 从 MapService 绑定）
    void setRouteSolver(std::function<graph::PathResult(int, int)> fn) { routeFn_ = std::move(fn); }

    // 数据刷新（MapService::dataChanged 后调用）：重建地图与起终点下拉框
    void refresh(const MapData& data);

    // 数据变化后路线已失效：清空结果与高亮（课程规则 3.6）
    void invalidateRoute();

signals:
    void statusMessage(const QString& text);

private slots:
    void onQueryRoute();
    void onClearRoute();
    void onSearchTextChanged(const QString& text);
    void onSearchResultClicked(int placeId);
    void onCampusChanged();

private:
    void showPlaceDetails(int placeId);
    void repopulateCombos();
    // 切校区/刷新共用：过滤该校区数据 -> 地图整张重画 -> 起终点下拉重填
    void applyCampus(const QString& campus);

    MapData data_;          // 全部校区数据
    MapData current_;       // 当前校区子集（地图与下拉框用它）
    QString currentCampus_;
    std::function<graph::PathResult(int, int)> routeFn_;

    QComboBox* campusCombo_;
    QLineEdit* searchEdit_;
    QListWidget* searchList_;
    QComboBox* startCombo_;
    QComboBox* endCombo_;
    QPushButton* swapBtn_;
    QPushButton* queryBtn_;
    QPushButton* clearBtn_;
    QListWidget* routeList_;
    QLabel* resultSummary_;
    QPushButton* asStartBtn_;
    QPushButton* asEndBtn_;

    MapView* mapView_;
};

} // namespace ui
