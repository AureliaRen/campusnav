#pragma once
// PathNetRepository.h —— 校园步行路网拓扑（参考数据，不参与最短路计算）
//
// 数据来源：sql/path_network.sql（由 OSM 步行路网投影到 1000x700 逻辑画布）
//   campus_path_node：路网节点（id 全局唯一，带校区与画布坐标）
//   campus_path_edge：路网边（双向，length_m 为该段真实米数）
//
// 用途：新增地点时把新地点吸附到最近路网节点，沿路网对它到各已有地点求最短路，
//       把走过的节点序列当作道路折点、把米数当作长度，生成「贴着真实道路走」的道路。
//       最短路计算仍走 place/road 图，本表只是几何参考，不影响原有算法。
//
// 兼容性：旧库（未导入 path_network.sql）没有这两张表，available() 返回 false，
//         调用方应降级为「只填坐标、不自动连线」，程序照常可跑。

#include "graph/Graph.h"

#include <QHash>
#include <QPointF>
#include <QSqlDatabase>
#include <QString>

namespace repository {

class PathNetRepository {
public:
    explicit PathNetRepository(QSqlDatabase db) : db_(std::move(db)) {}

    // 路网表是否存在（探测结果缓存，同一对象只查一次 information_schema）
    bool available();

    // 读取某校区的路网：节点坐标 + 邻接图（顶点 = 路网节点 id，边权 = 该段米数）
    // 校区无路网时返回 true 且两个输出都为空（不是错误）
    bool loadCampus(const QString& campus, QHash<int, QPointF>* coords, graph::Graph* net,
                    QString* err);

private:
    QSqlDatabase db_;
    bool probed_ = false;
    bool hasTables_ = false;
};

} // namespace repository