#include "Dijkstra.h"

#include <limits>

namespace graph {
namespace {

// ------------------------------------------------------------
// 二叉最小堆（自行实现，支持按（距离,顶点编号）比较）
// 采用「惰性删除」：松弛成功时直接压入新条目，出堆时跳过已确定的
// 或距离已过期的条目。总复杂度 O((V+E)·logV)。
// ------------------------------------------------------------
struct HeapItem {
    double dist;
    int vertex;
};

class MinHeap {
public:
    bool empty() const { return items_.empty(); }

    void push(double dist, int vertex) {
        items_.push_back({dist, vertex});
        siftUp(static_cast<int>(items_.size()) - 1);
    }

    HeapItem popMin() {
        const HeapItem top = items_.front();
        items_.front() = items_.back();
        items_.pop_back();
        if (!items_.empty()) siftDown(0);
        return top;
    }

private:
    std::vector<HeapItem> items_;

    static bool less(const HeapItem& a, const HeapItem& b) {
        if (a.dist != b.dist) return a.dist < b.dist;
        return a.vertex < b.vertex;  // 同距按顶点编号，保证结果确定性
    }

    void siftUp(int i) {
        while (i > 0) {
            const int parent = (i - 1) / 2;
            if (!less(items_[i], items_[parent])) break;
            std::swap(items_[i], items_[parent]);
            i = parent;
        }
    }

    void siftDown(int i) {
        const int n = static_cast<int>(items_.size());
        while (true) {
            const int l = 2 * i + 1;
            const int r = 2 * i + 2;
            int smallest = i;
            if (l < n && less(items_[l], items_[smallest])) smallest = l;
            if (r < n && less(items_[r], items_[smallest])) smallest = r;
            if (smallest == i) break;
            std::swap(items_[i], items_[smallest]);
            i = smallest;
        }
    }
};

constexpr double kInf = std::numeric_limits<double>::infinity();

// 唯一的一份 Dijkstra 主循环，shortestPath 与 shortestPathTree 共用。
// goal < 0 表示不早停（算完整棵最短路树）；否则终点出堆即收工。
// 返回时 dist / prev 已按内部下标填好。
void dijkstraRun(const Graph& g, int src, int goal, std::vector<double>* distOut,
                 std::vector<int>* prevOut) {
    const int n = g.vertexCount();
    std::vector<double> dist(static_cast<size_t>(n), kInf);
    std::vector<int> prev(static_cast<size_t>(n), -1);
    std::vector<bool> settled(static_cast<size_t>(n), false);

    MinHeap heap;
    if (src >= 0 && src < n) {
        dist[static_cast<size_t>(src)] = 0.0;
        heap.push(0.0, src);
    }

    while (!heap.empty()) {
        const HeapItem top = heap.popMin();
        const int u = top.vertex;

        if (settled[static_cast<size_t>(u)]) continue;          // 惰性删除：旧的重复条目
        if (top.dist > dist[static_cast<size_t>(u)]) continue;  // 距离已过期的条目

        settled[static_cast<size_t>(u)] = true;
        if (u == goal) break;  // 终点已确定，提前结束

        // 走到这里 dist[u] 必为有限值：堆里只会压入有限距离，上面两道 continue
        // 已把过期条目挡掉，所以不需要再判无穷（不对不可达距离做加法本身就成立）。
        const double du = dist[static_cast<size_t>(u)];
        for (const Edge& e : g.neighbors(u)) {
            const double nd = du + e.weight;
            if (nd < dist[static_cast<size_t>(e.toIndex)]) {  // 严格小于：等长路线保留先发现者
                dist[static_cast<size_t>(e.toIndex)] = nd;
                prev[static_cast<size_t>(e.toIndex)] = u;
                heap.push(nd, e.toIndex);
            }
        }
    }

    if (distOut) *distOut = std::move(dist);
    if (prevOut) *prevOut = std::move(prev);
}

} // namespace

PathResult shortestPath(const Graph& g, int startPlaceId, int goalPlaceId) {
    PathResult result;

    const int n = g.vertexCount();
    const int s = g.indexOf(startPlaceId);
    const int t = g.indexOf(goalPlaceId);
    if (n == 0 || s < 0 || t < 0) {
        return result;  // 端点不存在：不可达
    }

    // 同一地点：距离 0，路径只含自身（课程规定的特殊情况）
    if (s == t) {
        result.reachable = true;
        result.placeIds = {startPlaceId};
        result.totalDistance = 0.0;
        return result;
    }

    std::vector<double> dist;
    std::vector<int> prev;
    dijkstraRun(g, s, t, &dist, &prev);

    if (!(dist[static_cast<size_t>(t)] < kInf)) {
        return result;  // 不可达
    }

    // 由 prev 数组回溯路径，再反转为 起->终 顺序
    std::vector<int> reversed;
    for (int v = t; v != -1; v = prev[static_cast<size_t>(v)]) {
        reversed.push_back(v);
        if (v == s) break;
    }
    result.placeIds.reserve(reversed.size());
    for (auto it = reversed.rbegin(); it != reversed.rend(); ++it) {
        result.placeIds.push_back(g.placeIdOf(*it));
    }
    result.reachable = true;
    result.totalDistance = dist[static_cast<size_t>(t)];
    return result;
}

ShortestPathTree shortestPathTree(const Graph& g, int startPlaceId) {
    ShortestPathTree tree;
    tree.dist.assign(static_cast<size_t>(g.vertexCount()), kInf);
    tree.prev.assign(static_cast<size_t>(g.vertexCount()), -1);

    const int s = g.indexOf(startPlaceId);
    if (s < 0) return tree;  // 端点不在图中：全部不可达

    dijkstraRun(g, s, -1, &tree.dist, &tree.prev);  // goal=-1：不早停，算完整棵树
    return tree;
}

} // namespace graph
