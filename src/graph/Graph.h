#pragma once
// ============================================================
// Graph.h —— 无向带权图的邻接表实现（校园道路网络）
//
// 本模块为纯 C++ 实现，不依赖 Qt，可在不打开图形界面的情况下
// 使用测试数据独立验证（见 tests/test_graph.cpp）。
//
// 概念约定（课程要求）：
//   「地点编号」placeId：业务 id，来自数据库，可能不连续；
//   「算法内部下标」index：0..n-1 连续下标，Dijkstra 在此空间工作。
//   两者的映射由本类维护，算法不假设 编号==下标。
// ============================================================

#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace graph {

// 邻接表中的一条边：toIndex 为邻居顶点的内部下标，weight 为道路长度（米）
struct Edge {
    int toIndex = -1;
    double weight = 0.0;
};

class Graph {
public:
    // 添加顶点（地点）。placeId 重复时返回 false，不产生任何修改。
    bool addVertex(int placeId);

    // 添加一条无向边（道路）。以下情况返回 false 且不做修改：
    //   1) 任一端点顶点不存在；
    //   2) 两端点相同（自环，业务上不允许地点与自身成路）；
    //   3) weight <= 0（道路长度必须为正）；
    //   4) 该对顶点之间已存在边（同一对地点最多一条道路，A-B 与 B-A 视为同一条）。
    bool addEdge(int placeIdA, int placeIdB, double weight);

    // 顶点是否存在
    bool hasVertex(int placeId) const;

    // 顶点数（地点数）
    int vertexCount() const { return static_cast<int>(ids_.size()); }

    // 边数（道路数，无向边只计一次）
    int edgeCount() const;

    // 地点编号 -> 内部下标；不存在返回 -1
    int indexOf(int placeId) const;

    // 内部下标 -> 地点编号；下标非法返回 -1
    int placeIdOf(int index) const;

    // 某顶点的所有邻接边（按内部下标）。下标非法返回空表。
    const std::vector<Edge>& neighbors(int index) const;

private:
    std::vector<int> ids_;                          // 下标 -> 地点编号
    std::unordered_map<int, int> indexOf_;          // 地点编号 -> 下标
    std::vector<std::vector<Edge>> adj_;            // 邻接表
    std::unordered_set<long long> edgeSet_;         // 已存在的无向边集合，key = (小id<<32)|大id

    static long long pairKey(int a, int b) {
        // 64 位拼接（低 32 位放较小 id，高 32 位放较大 id），
        // 任意非负 INT 编号都不会碰撞（旧的 min*1e6+max 方案在编号≥1e6 时会）
        const unsigned long long lo = static_cast<unsigned long long>(a < b ? a : b);
        const unsigned long long hi = static_cast<unsigned long long>(a < b ? b : a);
        return static_cast<long long>((lo << 32) | hi);
    }
};

} // namespace graph
