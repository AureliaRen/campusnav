#include "MapService.h"

#include <utility>

#include "AuthService.h"
#include "repository/Database.h"
#include "repository/PathNetRepository.h"
#include "repository/PlaceRepository.h"
#include "repository/RoadRepository.h"

#include <QPointF>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace service {

MapService::MapService(repository::Database* db, AuthService* auth, QObject* parent)
    : QObject(parent), db_(db), auth_(auth) {}

bool MapService::loadAll(QString* err) {
    repository::PlaceRepository places(db_->handle());
    repository::RoadRepository roads(db_->handle());

    if (!places.listAll(&data_.places, err)) return false;
    if (!roads.listAll(&data_.roads, err)) return false;

    data_.rebuildIndex();
    rebuildGraph();
    return true;
}

const graph::Graph& MapService::graphOf(const QString& campus) const {
    static const graph::Graph kEmpty;
    auto it = graphs_.constFind(campus);
    return it == graphs_.constEnd() ? kEmpty : it.value();
}

graph::PathResult MapService::queryRoute(int startPlaceId, int goalPlaceId) const {
    const Place* s = data_.findPlace(startPlaceId);
    const Place* t = data_.findPlace(goalPlaceId);
    // 跨校区：两张图互不相连，直接判不可达（不进入算法，避免误判成"无路线"）
    if (s && t && s->campus != t->campus) {
        return graph::PathResult{};
    }
    const QString campus = s ? s->campus : (t ? t->campus : QString());
    return graph::shortestPath(graphOf(campus), startPlaceId, goalPlaceId);
}

bool MapService::requireAdmin(QString* err) const {
    if (!auth_->isAdmin()) {
        if (err) *err = QStringLiteral("需要管理员身份才能修改地图数据，请先登录。");
        return false;
    }
    return true;
}

bool MapService::validatePlaceBasic(const Place& p, QString* err) const {
    if (p.name.trimmed().isEmpty()) {
        if (err) *err = QStringLiteral("地点名称不能为空（可先去除首尾空格再试）");
        return false;
    }
    if (!Campus::kAll.contains(p.campus)) {
        if (err) *err = QStringLiteral("校区不合法，必须是：东校区/西校区");
        return false;
    }
    if (!PlaceCategory::kAll.contains(p.category)) {
        if (err) *err = QStringLiteral("地点类别不合法，必须是：教学/生活/运动/出入口/其他");
        return false;
    }
    if (!p.isValidPosition()) {
        if (err) *err = QStringLiteral("坐标超出范围：X 必须在 0~1000，Y 必须在 0~700 内");
        return false;
    }
    return true;
}

void MapService::rebuildGraph() {
    graphs_.clear();
    // 先建各校区的顶点，再按校区加边（边只在同校区内成立）
    for (const Place& p : data_.places) {
        graphs_[p.campus].addVertex(p.id);
    }
    for (const Road& r : data_.roads) {
        const Place* a = data_.findPlace(r.placeAId);
        const Place* b = data_.findPlace(r.placeBId);
        // 防御：端点缺失或跨校区（数据不一致）的边直接跳过，不让程序崩溃
        if (!a || !b || a->campus != b->campus) continue;
        graphs_[a->campus].addEdge(r.placeAId, r.placeBId, static_cast<double>(r.lengthM));
    }
}

// ---------------- 地点维护 ----------------

bool MapService::addPlace(Place p, int* newId, QString* err, bool autoConnect,
                          AutoConnectSummary* summary) {
    if (!requireAdmin(err)) return false;
    if (!validatePlaceBasic(p, err)) return false;
    p.name = p.name.trimmed();

    repository::PlaceRepository repo(db_->handle());
    bool exists = false;
    if (!repo.nameExists(p.name, 0, &exists, err)) return false;
    if (exists) {
        if (err) *err = QStringLiteral("地点名称「%1」已存在，不允许重名").arg(p.name);
        return false;
    }

    // 数据库成功后才更新内存
    if (!repo.insert(p, newId, err)) return false;
    p.id = newId ? *newId : 0;
    data_.places.append(p);
    data_.rebuildIndex();

    // 自动连线只读写 data_.places/roads，不碰 graphs_，所以建图放到铺路之后做一次即可
    // （原本这里建一遍、铺完再建一遍，第一遍的结果立刻被覆盖）。
    if (autoConnect) {
        connectPlaceToPathNet(p.id, summary);  // 失败不影响地点本身，原因写进 summary
    }
    rebuildGraph();
    emit dataChanged();  // 数据失效：界面清空旧路线
    return true;
}

bool MapService::updatePlace(const Place& p, QString* err) {
    if (!requireAdmin(err)) return false;
    if (!validatePlaceBasic(p, err)) return false;

    Place updated = p;
    updated.name = updated.name.trimmed();

    repository::PlaceRepository repo(db_->handle());
    bool exists = false;
    if (!repo.nameExists(updated.name, updated.id, &exists, err)) return false;
    if (exists) {
        if (err) *err = QStringLiteral("地点名称「%1」已存在，不允许重名").arg(updated.name);
        return false;
    }

    // 改校区会让已有道路变成跨校区无效边，必须先确认该地点没有关联道路
    const Place* old = data_.findPlace(updated.id);
    const int oldRoadCount = data_.roadCountOf(updated.id);   // 查一次：判断与提示用同一个数
    if (old && old->campus != updated.campus && oldRoadCount > 0) {
        if (err) {
            *err = QStringLiteral(
                "地点「%1」还有 %2 条关联道路，改校区会让这些道路跨校区失效。\n"
                "请先删除这些道路，或新建一个该校区的地点。")
                       .arg(updated.name)
                       .arg(oldRoadCount);
        }
        return false;
    }

    if (!repo.update(updated, err)) return false;

    for (int i = 0; i < data_.places.size(); ++i) {
        if (data_.places[i].id == updated.id) {
            data_.places[i] = updated;
            break;
        }
    }
    data_.rebuildIndex();
    rebuildGraph();
    emit dataChanged();
    return true;
}

bool MapService::deletePlace(int placeId, QString* err) {
    if (!requireAdmin(err)) return false;
    if (!data_.findPlace(placeId)) {
        if (err) *err = QStringLiteral("地点不存在或已被删除");
        return false;
    }

    repository::PlaceRepository repo(db_->handle());
    if (!repo.removeCascade(placeId, err)) return false;  // 事务：先删道路再删地点

    data_.roads.removeIf([placeId](const Road& r) { return r.connects(placeId); });
    for (int i = 0; i < data_.places.size(); ++i) {
        if (data_.places[i].id == placeId) {
            data_.places.removeAt(i);
            break;
        }
    }
    data_.rebuildIndex();
    rebuildGraph();
    emit dataChanged();
    return true;
}

// ---------------- 道路维护 ----------------

namespace {
// 道路业务校验（写前统一检查；端点顺序规范化为 A<B）
bool validateAndNormalizeRoad(const MapData& data, Road* r, QString* err) {
    if (r->placeAId == r->placeBId) {
        if (err) *err = QStringLiteral("道路两个端点不能是同一地点");
        return false;
    }
    const Place* a = data.findPlace(r->placeAId);
    const Place* b = data.findPlace(r->placeBId);
    if (!a || !b) {
        if (err) *err = QStringLiteral("道路端点地点不存在，请重新选择");
        return false;
    }
    if (a->campus != b->campus) {
        if (err) {
            *err = QStringLiteral("道路两端点必须属于同一校区（%1 / %2），跨校区不能修路")
                       .arg(a->campus, b->campus);
        }
        return false;
    }
    if (r->lengthM <= 0) {
        if (err) *err = QStringLiteral("道路长度必须为正整数（单位：米）");
        return false;
    }
    if (r->placeAId > r->placeBId) {
        std::swap(r->placeAId, r->placeBId);          // 规范化：A < B
        std::swap(r->nameA, r->nameB);
    }
    return true;
}
} // namespace

bool MapService::addRoad(Road r, int* newId, QString* err) {
    if (!requireAdmin(err)) return false;
    if (!validateAndNormalizeRoad(data_, &r, err)) return false;

    repository::RoadRepository repo(db_->handle());
    bool exists = false;
    if (!repo.existsBetween(r.placeAId, r.placeBId, 0, &exists, err)) return false;
    if (exists) {
        if (err) *err = QStringLiteral("这两个地点之间已存在一条道路，不允许重复添加");
        return false;
    }

    if (!repo.insert(r, newId, err)) return false;
    r.id = newId ? *newId : 0;
    data_.roads.append(r);
    rebuildGraph();
    emit dataChanged();
    return true;
}

bool MapService::updateRoad(const Road& r, QString* err) {
    if (!requireAdmin(err)) return false;

    Road updated = r;
    if (!validateAndNormalizeRoad(data_, &updated, err)) return false;

    repository::RoadRepository repo(db_->handle());
    bool exists = false;
    if (!repo.existsBetween(updated.placeAId, updated.placeBId, updated.id, &exists, err)) {
        return false;
    }
    if (exists) {
        if (err) *err = QStringLiteral("这两个地点之间已存在另一条道路，不允许重复");
        return false;
    }

    if (!repo.update(updated, err)) return false;

    for (int i = 0; i < data_.roads.size(); ++i) {
        if (data_.roads[i].id == updated.id) {
            data_.roads[i] = updated;
            break;
        }
    }
    rebuildGraph();
    emit dataChanged();
    return true;
}

bool MapService::deleteRoad(int roadId, QString* err) {
    if (!requireAdmin(err)) return false;

    repository::RoadRepository repo(db_->handle());
    if (!repo.remove(roadId, err)) return false;

    data_.roads.removeIf([roadId](const Road& r) { return r.id == roadId; });
    rebuildGraph();
    emit dataChanged();
    return true;
}

// ---------------- 沿步行路网自动铺路 ----------------
//
// 这一段的整体流程（对应开发手册 §11.2 的 C 档）：
//   读路网 -> 吸附新地点 -> 算单源最短路树 -> 挑候选邻居 -> 铺折点 -> 落库
// 拆成几个静态函数是为了每段都能单独读懂；逻辑与拆分前逐行等价。

namespace {

// 把路网最短路（节点 id 序列）转成折点：去掉首尾（两端由地点本身给出），
// 并把相邻极近的点合并，避免一条路塞进上百个几乎重合的折点。
QVector<QPointF> traceToPoints(const std::vector<int>& path, const QHash<int, QPointF>& coords) {
    QVector<QPointF> pts;
    for (size_t i = 1; i + 1 < path.size(); ++i) {
        const QPointF pt = coords.value(path[i]);
        if (!pts.isEmpty()) {
            const QPointF d = pt - pts.last();
            if (std::hypot(d.x(), d.y()) < 3.0) continue;  // 3 像素内视为同一个点
        }
        pts.append(pt);
    }
    return pts;
}

// 点到线段的距离（端点重合时退化为点到点）。折点走廊过滤用。
double pointSegmentDistance(const QPointF& p, const QPointF& a, const QPointF& b) {
    const QPointF ab = b - a;
    const double len2 = ab.x() * ab.x() + ab.y() * ab.y();
    if (len2 <= 1e-12) return std::hypot(p.x() - a.x(), p.y() - a.y());
    const double raw = ((p.x() - a.x()) * ab.x() + (p.y() - a.y()) * ab.y()) / len2;
    const double t = qBound(0.0, raw, 1.0);
    return std::hypot(p.x() - (a.x() + ab.x() * t), p.y() - (a.y() + ab.y() * t));
}

// 把某点吸附到最近的路网节点，返回该节点 id 与吸附距离（像素）。
// 找不到（空表）时返回 -1。
struct SnapResult {
    int nodeId = -1;
    double pixels = std::numeric_limits<double>::infinity();
};

SnapResult snapToNearestNode(const QHash<int, QPointF>& coords, const QPointF& at) {
    SnapResult best;
    for (auto it = coords.constBegin(); it != coords.constEnd(); ++it) {
        const double d = std::hypot(it.value().x() - at.x(), it.value().y() - at.y());
        if (d < best.pixels) {
            best.pixels = d;
            best.nodeId = it.key();
        }
    }
    return best;
}

// 折线质检：裁剪后的路网是碎片化的，个别最短路会绕出「大 V」形状的画外支路。
// 规则：任一折点离「两地点连线」超过 0.6 倍直线 + 30 px 就丢掉该点；
// 丢完剩下的折线长度仍超过直线 2.2 倍，就整条退化为直连（宁可直，不要怪线）。
QVector<QPointF> buildCorridorPoints(const QVector<QPointF>& raw, const QPointF& from,
                                     const QPointF& to) {
    const double directPx = std::hypot(to.x() - from.x(), to.y() - from.y());
    const double corridor = directPx * 0.6 + 30.0;

    QVector<QPointF> kept;
    kept.reserve(raw.size());
    for (const QPointF& pt : raw) {
        if (pointSegmentDistance(pt, from, to) <= corridor) kept.append(pt);
    }

    double polyPx = 0.0;
    QPointF prev = from;
    for (const QPointF& pt : kept) {
        polyPx += std::hypot(pt.x() - prev.x(), pt.y() - prev.y());
        prev = pt;
    }
    polyPx += std::hypot(to.x() - prev.x(), to.y() - prev.y());
    if (directPx < 1e-9 || polyPx > directPx * 2.2) kept.clear();
    return kept;
}

// 一个候选邻居：已有地点 + 它在路网上的落点 + 两种距离口径（米）。
struct NeighborCand {
    int placeId = 0;
    int nodeIndex = -1;
    double netMeters = 0.0;
    double directMeters = 0.0;
};

// 给每个同校区、已接入路网的既有地点挑最近路网节点，按路网距离升序返回。
QVector<NeighborCand> rankNeighborCandidates(const MapData& data, const QHash<int, QPointF>& coords,
                                             const graph::Graph& net,
                                             const graph::ShortestPathTree& tree, int placeId,
                                             const QString& campus, double mPerPx) {
    const Place* target = data.findPlace(placeId);
    if (!target) return {};

    QVector<NeighborCand> cands;
    for (const Place& other : data.places) {
        if (other.id == placeId || other.campus != campus) continue;
        if (data.roadCountOf(other.id) == 0) continue;  // 孤立地点不当锚点

        const SnapResult snap = snapToNearestNode(coords, QPointF(other.posX, other.posY));
        const int idx = net.indexOf(snap.nodeId);
        if (idx < 0 || !(tree.dist[static_cast<size_t>(idx)] < std::numeric_limits<double>::infinity())) {
            continue;
        }
        NeighborCand c;
        c.placeId = other.id;
        c.nodeIndex = idx;
        c.netMeters = tree.dist[static_cast<size_t>(idx)] + snap.pixels * mPerPx;
        c.directMeters = std::hypot(other.posX - target->posX, other.posY - target->posY) * mPerPx;
        cands.append(c);
    }
    std::sort(cands.begin(), cands.end(),
              [](const NeighborCand& a, const NeighborCand& b) { return a.netMeters < b.netMeters; });
    return cands;
}

// 从树的父节点数组回溯出一条路网节点序列（源点 -> 目标节点）。
// 回溯不到源点说明不连通，返回空。
std::vector<int> tracePath(const graph::ShortestPathTree& tree, int nodeIndex, int src) {
    std::vector<int> path;
    for (int cur = nodeIndex; cur >= 0; cur = tree.prev[static_cast<size_t>(cur)]) {
        path.push_back(cur);
        if (cur == src) break;
    }
    if (path.empty() || path.back() != src) return {};
    std::reverse(path.begin(), path.end());
    return path;
}

} // namespace

int MapService::connectPlaceToPathNet(int placeId, AutoConnectSummary* summary) {
    if (summary) *summary = AutoConnectSummary{};

    const Place* target = data_.findPlace(placeId);
    if (!target) return 0;
    const QString campus = target->campus;

    repository::PathNetRepository pathNet(db_->handle());
    QHash<int, QPointF> coords;
    graph::Graph net;
    QString loadErr;
    if (!pathNet.loadCampus(campus, &coords, &net, &loadErr)) {
        if (summary) summary->text = QStringLiteral("路网数据读取失败（%1），未自动连线。").arg(loadErr);
        return 0;
    }
    if (summary) summary->pathNetAvailable = !coords.isEmpty();
    if (coords.isEmpty()) {
        if (summary) {
            summary->text = QStringLiteral("未导入校园路网（sql/path_network.sql），该地点目前没有连接任何道路，"
                                           "请到「道路管理」手工新增道路。");
        }
        return 0;
    }

    // 1) 吸附新地点。比例尺按校区固定（见 Campus::metersPerPixel），
    //    超过 400 m 视为离路网太远，不硬接。
    const double mPerPx = Campus::metersPerPixel(campus);
    const SnapResult snap = snapToNearestNode(coords, QPointF(target->posX, target->posY));
    if (snap.nodeId < 0 || snap.pixels * mPerPx > 400.0) {
        if (summary) {
            summary->text = QStringLiteral("新地点离校园步道约 %1 米，超出自动连线范围（400 米），"
                                           "请到「道路管理」手工新增道路。")
                                .arg(qRound(snap.pixels * mPerPx));
        }
        return 0;
    }

    // 2) 路网最短路树：一次算完「吸附点到所有路网节点」的距离与父节点。
    //    复用 graph::shortestPathTree，不再另写一份 O(V²) 的 Dijkstra。
    const int src = net.indexOf(snap.nodeId);
    if (src < 0) return 0;
    const graph::ShortestPathTree tree = graph::shortestPathTree(net, snap.nodeId);

    // 3) 候选邻居按路网距离排序
    const QVector<NeighborCand> cands =
        rankNeighborCandidates(data_, coords, net, tree, placeId, campus, mPerPx);

    // 4) 逐条铺路并落库
    repository::RoadRepository repo(db_->handle());
    int created = 0;
    QSet<QString> failed;   // 单条道路写库失败的原因（去重后进 summary，不静默丢弃）
    constexpr int kMaxNeighbors = 3;

    for (const NeighborCand& c : cands) {
        if (created >= kMaxNeighbors) break;

        bool exists = false;
        QString qerr;
        if (!repo.existsBetween(placeId, c.placeId, 0, &exists, &qerr)) continue;
        if (exists) continue;

        // 长度取「路网米数」与「直线 1.8 倍 + 20 米」中较小者：路网绕得离谱时不采信
        const double shortest = qMin(c.netMeters, c.directMeters * 1.8 + 20.0);
        if (shortest < 15.0) continue;    // 太近，铺出来是重叠的短线
        if (shortest > 1200.0) continue;  // 太远，多半不是相邻地点

        const std::vector<int> path = tracePath(tree, c.nodeIndex, src);
        if (path.empty()) continue;  // 回溯不到源点 = 不连通

        const Place* other = data_.findPlace(c.placeId);
        if (!other) continue;  // 数据不一致时跳过，不崩

        // road 表有 CHECK (place_a < place_b)，新地点编号通常更大，
        // 必须按编号规范化端点顺序（否则 INSERT 被约束拒绝，铺不出路）。
        const bool swap = placeId > c.placeId;
        Road r;
        r.placeAId = swap ? c.placeId : placeId;
        r.placeBId = swap ? placeId : c.placeId;
        r.nameA = swap ? other->name : target->name;
        r.nameB = swap ? target->name : other->name;
        r.lengthM = static_cast<int>(std::lround(shortest));
        r.points = buildCorridorPoints(traceToPoints(path, coords),
                                       QPointF(target->posX, target->posY),
                                       QPointF(other->posX, other->posY));
        if (swap) std::reverse(r.points.begin(), r.points.end());  // 折点方向随端点规范化翻转

        int newRoadId = 0;
        QString ierr;
        if (!repo.insert(r, &newRoadId, &ierr)) {
            if (!ierr.isEmpty()) failed.insert(ierr);
            continue;
        }
        r.id = newRoadId;
        data_.roads.append(r);
        ++created;
    }

    if (summary) {
        summary->created = created;
        if (created > 0) {
            summary->text = QStringLiteral("已沿校园步道自动连接 %1 条道路（%2）")
                                .arg(created)
                                .arg(target->name);
        } else {
            summary->text = QStringLiteral("附近没有可连接的地点，请到「道路管理」手工新增道路。");
        }
        if (!failed.isEmpty()) {
            summary->text += QStringLiteral("（另有 %1 条写入失败：%2）")
                                 .arg(failed.size())
                                 .arg(*failed.constBegin());
        }
    }
    return created;
}

} // namespace service
