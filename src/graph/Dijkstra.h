#pragma once
// ============================================================
// Dijkstra.h —— 自行实现的最短路径算法（不含图形界面依赖）
//
// 课程要求：不得调用现成图算法库代替核心过程；优先队列（二叉最小堆）
// 亦为自行实现，见本目录内 MinHeap。
//
// 算法约定：
//   1) 无穷大使用 std::numeric_limits<double>::infinity()，松弛前先检查
//      当前距离是否为无穷，避免对不可达距离做无意义加法（不会溢出）；
//   2) 松弛条件为「严格小于」，即存在多条等长最短路线时保留最先发现的
//      一条；堆内以（距离，内部下标）排序，结果确定、可复现；
//   3) 返回结果至少包含：是否可达、路径上的地点编号序列（含起终点）、
//      总距离（米）。界面层据此显示，算法本体不写在任何按钮点击函数中。
// ============================================================

#include "Graph.h"

#include <vector>

namespace graph {

struct PathResult {
    bool reachable = false;        // 两点是否连通
    std::vector<int> placeIds;     // 途径地点编号序列（起 -> 终；不可达时为空）
    double totalDistance = 0.0;    // 总距离（米）；可达时 > 0，起终相同为 0
    int roadSegments() const {     // 经过的道路段数
        return reachable ? static_cast<int>(placeIds.size()) - 1 : 0;
    }
};

// 计算从 startPlaceId 到 goalPlaceId 的最短路线。
// 任一端点编号不在图中时，返回 reachable=false。
PathResult shortestPath(const Graph& g, int startPlaceId, int goalPlaceId);

// 单源最短路树：从 startPlaceId 出发到**所有**顶点的距离与父节点。
// 下标空间与 Graph 内部下标一致（0..vertexCount()-1），不是地点编号。
// prev[i] == -1 表示 i 不可达（源点自身也是 -1，它没有父节点）。
//
// 存在的理由：新增地点自动连入路网时，一次要拿到「吸附节点到所有既有地点」
// 的距离与回溯父节点，逐个调用 shortestPath 等于把同一趟 Dijkstra 跑 N 遍。
// 走 tree 版一次算完，且与 shortestPath 共用同一份堆实现——两条入口不会各自漂移。
struct ShortestPathTree {
    std::vector<double> dist;   // 到各内部下标的最短距离（米）
    std::vector<int> prev;      // 各内部下标的父节点内部下标；-1 = 无（源点或不可达）
};
ShortestPathTree shortestPathTree(const Graph& g, int startPlaceId);

} // namespace graph
