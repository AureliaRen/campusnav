#include "Graph.h"

namespace graph {

bool Graph::addVertex(int placeId) {
    if (indexOf_.count(placeId)) {
        return false;  // 编号重复
    }
    indexOf_[placeId] = static_cast<int>(ids_.size());
    ids_.push_back(placeId);
    adj_.emplace_back();
    return true;
}

bool Graph::addEdge(int placeIdA, int placeIdB, double weight) {
    if (placeIdA == placeIdB) return false;            // 自环
    if (!(weight > 0.0)) return false;                 // 长度必须为正（同时拒绝 NaN）

    auto itA = indexOf_.find(placeIdA);
    auto itB = indexOf_.find(placeIdB);
    if (itA == indexOf_.end() || itB == indexOf_.end()) return false;  // 端点不存在

    // 同一对地点最多一条道路。insert 返回 second=false 说明已存在；
    // 用 insert 的返回值代替「先 count 再赋值」，省掉一次哈希桶查找。
    const long long key = pairKey(placeIdA, placeIdB);
    if (!edgeSet_.insert(key).second) return false;

    const int a = itA->second;
    const int b = itB->second;
    adj_[a].push_back({b, weight});
    adj_[b].push_back({a, weight});                    // 无向边：邻接表加入两个方向
    return true;
}

bool Graph::hasVertex(int placeId) const {
    return indexOf_.count(placeId) > 0;
}

int Graph::edgeCount() const {
    int total = 0;
    for (const auto& list : adj_) {
        total += static_cast<int>(list.size());
    }
    return total / 2;  // 每条无向边在邻接表中出现两次
}

int Graph::indexOf(int placeId) const {
    auto it = indexOf_.find(placeId);
    return it == indexOf_.end() ? -1 : it->second;
}

int Graph::placeIdOf(int index) const {
    if (index < 0 || index >= static_cast<int>(ids_.size())) return -1;
    return ids_[index];
}

const std::vector<Edge>& Graph::neighbors(int index) const {
    static const std::vector<Edge> kEmpty;
    if (index < 0 || index >= static_cast<int>(adj_.size())) return kEmpty;
    return adj_[index];
}

} // namespace graph
