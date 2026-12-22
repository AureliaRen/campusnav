#pragma once
// MapService.h —— 校园地图业务服务（业务校验 + 权限检查 + 操作协调）
//
// 职责：
//   1) 从数据库加载地点与道路，构建内存快照 MapData；
//   2) 按校区分别重建邻接表图（两校区道路网互不相连，混算无意义）；
//   3) 地点/道路每次变化后重建图，并清空旧路线结果（数据已失效）；
//   4) 全部写操作先做业务校验（重名、坐标范围、自环、重复道路、正长度），
//      再经权限检查（管理员），数据库操作成功后才更新内存与通知界面；
//      任何一步失败都不假报成功。
//   5) 最短路线查询委托纯算法模块 graph::shortestPath。
//   6) 新增地点后可沿「校园步行路网」（campus_path_node/edge，来自 OSM 投影）
//      自动铺 2~3 条带折点的道路，让新地点立刻进入路网、可查路线；
//      该路网只是几何参考，最短路仍算在 place/road 图上，算法未被替代。

#include "model/MapData.h"
#include "graph/Graph.h"
#include "graph/Dijkstra.h"

#include <QHash>
#include <QObject>
#include <QString>

// 仓库层类的前向声明必须放在全局作用域：
// 若嵌套在 namespace service 内，会让 service 内部对 repository:: 的
// 引用被遮蔽到 service::repository，导致跨头文件解析错乱。
namespace repository {
class Database;
class PlaceRepository;
class RoadRepository;
}

namespace service {

class AuthService;

class MapService : public QObject {
    Q_OBJECT
public:
    MapService(repository::Database* db, AuthService* auth, QObject* parent = nullptr);

    // 启动时加载全部数据并按校区重建图。失败返回 false（界面应提示后退出或重试）。
    bool loadAll(QString* err);

    const MapData& data() const { return data_; }

    // 指定校区的图（不存在该校区时返回空图引用）
    const graph::Graph& graphOf(const QString& campus) const;

    // ---------- 查询（游客可用） ----------
    // 起终点必须属于同一校区；跨校区返回不可达并给出说明
    graph::PathResult queryRoute(int startPlaceId, int goalPlaceId) const;

    // 自动连线结果（新增地点后给界面的一句话说明）
    struct AutoConnectSummary {
        bool pathNetAvailable = false;  // 是否读到路网表（旧库没导 path_network.sql 时为 false）
        int created = 0;                // 实际铺出的道路条数
        QString text;                   // 给状态栏/对话框的说明（成功与失败都填）
    };

    // ---------- 地点维护（仅管理员；服务层二次权限检查） ----------
    // autoConnect=true 时，落库成功后沿步行路网给新地点铺 2~3 条道路；
    // 失败不影响地点本身（地点照常创建），原因写进 summary。
    bool addPlace(Place p, int* newId, QString* err, bool autoConnect = false,
                  AutoConnectSummary* summary = nullptr);
    bool updatePlace(const Place& p, QString* err);
    bool deletePlace(int placeId, QString* err);   // 事务级联删除关联道路

    // ---------- 道路维护（仅管理员；服务层二次权限检查） ----------
    bool addRoad(Road r, int* newId, QString* err);
    bool updateRoad(const Road& r, QString* err);
    bool deleteRoad(int roadId, QString* err);

signals:
    // 数据变化后发出；界面刷新列表/地图并清空旧路线
    void dataChanged();

private:
    bool requireAdmin(QString* err) const;
    // 业务校验（不查库的部分）：名称非空、校区合法、类别合法、坐标在画布内
    bool validatePlaceBasic(const Place& p, QString* err) const;
    // 重建各校区的邻接表图。不会失败（坏数据在加载时已挡掉，残留的无效边跳过），
    // 所以不返回 bool——原来恒 true 的返回值只会让调用点多出一个走不到的分支。
    void rebuildGraph();

    // 沿某校区步行路网给 placeId 铺路，返回铺出的条数（0 表示没找到合适目标）
    int connectPlaceToPathNet(int placeId, AutoConnectSummary* summary);

    repository::Database* db_;
    AuthService* auth_;
    MapData data_;
    QHash<QString, graph::Graph> graphs_;   // 校区 -> 该校区邻接表图
};


} // namespace service
