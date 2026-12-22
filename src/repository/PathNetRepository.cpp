#include "PathNetRepository.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace repository {

namespace {
bool probeTables(QSqlDatabase db) {
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM information_schema.TABLES "
        "WHERE TABLE_SCHEMA = DATABASE() "
        "AND TABLE_NAME IN ('campus_path_node','campus_path_edge')"));
    if (!q.exec() || !q.next()) return false;
    return q.value(0).toInt() >= 2;
}

bool fail(const QSqlQuery& q, const QString& what, QString* err) {
    if (err) *err = what + QStringLiteral("：") + q.lastError().text();
    return false;
}
} // namespace

bool PathNetRepository::available() {
    if (!probed_) {
        hasTables_ = probeTables(db_);
        probed_ = true;
    }
    return hasTables_;
}

bool PathNetRepository::loadCampus(const QString& campus, QHash<int, QPointF>* coords,
                                   graph::Graph* net, QString* err) {
    coords->clear();
    *net = graph::Graph{};
    if (!available()) return true;  // 旧库降级：没有路网，调用方按「无参考几何」处理

    QSqlQuery nq(db_);
    nq.prepare(QStringLiteral(
        "SELECT id, pos_x, pos_y FROM campus_path_node WHERE campus = ? ORDER BY id ASC"));
    nq.addBindValue(campus);
    if (!nq.exec()) return fail(nq, QStringLiteral("读取路网节点失败"), err);
    while (nq.next()) {
        const int id = nq.value(0).toInt();
        coords->insert(id, QPointF(nq.value(1).toDouble(), nq.value(2).toDouble()));
        net->addVertex(id);
    }
    if (coords->isEmpty()) return true;  // 该校区没有路网数据

    QSqlQuery eq(db_);
    eq.prepare(QStringLiteral(
        "SELECT node_a, node_b, length_m FROM campus_path_edge WHERE campus = ?"));
    eq.addBindValue(campus);
    if (!eq.exec()) return fail(eq, QStringLiteral("读取路网边失败"), err);
    while (eq.next()) {
        net->addEdge(eq.value(0).toInt(), eq.value(1).toInt(), eq.value(2).toDouble());
    }
    return true;
}

} // namespace repository