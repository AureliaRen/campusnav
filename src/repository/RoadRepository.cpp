#include "RoadRepository.h"

#include <QHash>
#include <QPointF>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace repository {

namespace {
// 旧库（v1）没有 road_point 表。这里探测一次，缺表时把道路当作「无折点」
// 的直线处理，读写都能跑（只是画不出真实走向）。
bool probePointTable(QSqlDatabase db) {
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM information_schema.TABLES "
        "WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'road_point'"));
    if (!q.exec() || !q.next()) return false;
    return q.value(0).toInt() > 0;
}
} // namespace

Road RoadRepository::readRow(const QSqlQuery& q) {
    Road r;
    r.id = q.value(0).toInt();
    r.placeAId = q.value(1).toInt();
    r.placeBId = q.value(2).toInt();
    r.lengthM = q.value(3).toInt();
    r.nameA = q.value(4).toString();
    r.nameB = q.value(5).toString();
    return r;
}

bool RoadRepository::reportErr(const QSqlQuery& q, const QString& what, QString* err) {
    if (err) {
        *err = what + QStringLiteral("：") + q.lastError().text();
    }
    return false;
}

bool RoadRepository::hasPointTable() const { return probePointTable(db_); }

bool RoadRepository::listAll(QVector<Road>* out, QString* err) {
    out->clear();
    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "SELECT r.id, r.place_a, r.place_b, r.length_m, pa.name, pb.name "
        "FROM road r "
        "JOIN place pa ON pa.id = r.place_a "
        "JOIN place pb ON pb.id = r.place_b "
        "ORDER BY r.id ASC"));
    if (!q.exec()) return reportErr(q, QStringLiteral("读取道路列表失败"), err);
    while (q.next()) {
        out->append(readRow(q));
    }

    if (!hasPointTable()) return true;  // 旧库：道路一律按直线绘制

    // 折点一次性全部读回来再按道路分发：85 条路 ~486 个折点，
    // 一次查询远比每条道路查一次快，也不受连接池限制。
    QSqlQuery pq(db_);
    pq.prepare(QStringLiteral(
        "SELECT road_id, pos_x, pos_y FROM road_point ORDER BY road_id ASC, seq ASC"));
    if (!pq.exec()) return reportErr(pq, QStringLiteral("读取道路折点失败"), err);
    QHash<int, int> indexOf;  // 道路编号 -> out 中的下标
    for (int i = 0; i < out->size(); ++i) indexOf.insert(out->at(i).id, i);
    while (pq.next()) {
        const auto it = indexOf.constFind(pq.value(0).toInt());
        if (it == indexOf.constEnd()) continue;  // 防御：孤立折点，跳过
        (*out)[it.value()].points.append(QPointF(pq.value(1).toDouble(), pq.value(2).toDouble()));
    }
    return true;
}

bool RoadRepository::replacePoints(int roadId, const QVector<QPointF>& points, QString* err) {
    QSqlQuery del(db_);
    del.prepare(QStringLiteral("DELETE FROM road_point WHERE road_id = ?"));
    del.addBindValue(roadId);
    if (!del.exec()) return reportErr(del, QStringLiteral("清除旧折点失败"), err);

    QSqlQuery ins(db_);
    ins.prepare(QStringLiteral(
        "INSERT INTO road_point (road_id, seq, pos_x, pos_y) VALUES (?, ?, ?, ?)"));
    for (int i = 0; i < points.size(); ++i) {
        ins.addBindValue(roadId);
        ins.addBindValue(i + 1);          // seq 从 1 开始，沿 place_a -> place_b 方向
        ins.addBindValue(points.at(i).x());
        ins.addBindValue(points.at(i).y());
        if (!ins.exec()) return reportErr(ins, QStringLiteral("写入道路折点失败"), err);
    }
    return true;
}

bool RoadRepository::insert(const Road& r, int* newId, QString* err) {
    const bool withPoints = hasPointTable();
    if (withPoints && !db_.transaction()) {
        if (err) *err = QStringLiteral("无法开启数据库事务：") + db_.lastError().text();
        return false;
    }

    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "INSERT INTO road (place_a, place_b, length_m) VALUES (?, ?, ?)"));
    q.addBindValue(r.placeAId);
    q.addBindValue(r.placeBId);
    q.addBindValue(r.lengthM);
    if (!q.exec()) {
        reportErr(q, QStringLiteral("新增道路失败"), err);
        if (withPoints) db_.rollback();
        return false;
    }
    const int rid = q.lastInsertId().toInt();

    if (withPoints) {
        if (!replacePoints(rid, r.points, err)) {
            db_.rollback();
            return false;
        }
        if (!db_.commit()) {
            if (err) *err = QStringLiteral("提交事务失败：") + db_.lastError().text();
            db_.rollback();
            return false;
        }
    }
    if (newId) *newId = rid;
    return true;
}

bool RoadRepository::update(const Road& r, QString* err) {
    const bool withPoints = hasPointTable();
    if (withPoints && !db_.transaction()) {
        if (err) *err = QStringLiteral("无法开启数据库事务：") + db_.lastError().text();
        return false;
    }

    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "UPDATE road SET place_a = ?, place_b = ?, length_m = ? WHERE id = ?"));
    q.addBindValue(r.placeAId);
    q.addBindValue(r.placeBId);
    q.addBindValue(r.lengthM);
    q.addBindValue(r.id);
    if (!q.exec()) {
        reportErr(q, QStringLiteral("修改道路失败"), err);
        if (withPoints) db_.rollback();
        return false;
    }
    if (q.numRowsAffected() <= 0) {
        if (err) *err = QStringLiteral("修改道路失败：目标道路不存在（0 行受影响）");
        if (withPoints) db_.rollback();
        return false;
    }

    if (withPoints) {
        // 端点或长度变了，旧折点必然失效：整体替换成新的一组
        if (!replacePoints(r.id, r.points, err)) {
            db_.rollback();
            return false;
        }
        if (!db_.commit()) {
            if (err) *err = QStringLiteral("提交事务失败：") + db_.lastError().text();
            db_.rollback();
            return false;
        }
    }
    return true;
}

bool RoadRepository::remove(int roadId, QString* err) {
    // 折点由外键 ON DELETE CASCADE 自动清理，无需显式删除；
    // 旧库没有该表，也就没有需要清理的折点。
    QSqlQuery q(db_);
    q.prepare(QStringLiteral("DELETE FROM road WHERE id = ?"));
    q.addBindValue(roadId);
    if (!q.exec()) return reportErr(q, QStringLiteral("删除道路失败"), err);
    if (q.numRowsAffected() <= 0) {
        if (err) *err = QStringLiteral("删除道路失败：目标道路不存在（0 行受影响）");
        return false;
    }
    return true;
}

bool RoadRepository::existsBetween(int placeAId, int placeBId, int excludeId,
                                   bool* exists, QString* err) {
    // 无向道路只存一次且规范化 place_a < place_b，两种方向都查一遍以稳妥
    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM road "
        "WHERE id <> ? AND "
        "((place_a = ? AND place_b = ?) OR (place_a = ? AND place_b = ?))"));
    q.addBindValue(excludeId);
    q.addBindValue(placeAId);
    q.addBindValue(placeBId);
    q.addBindValue(placeBId);
    q.addBindValue(placeAId);
    if (!q.exec()) return reportErr(q, QStringLiteral("检查重复道路失败"), err);
    *exists = q.next() && q.value(0).toInt() > 0;
    return true;
}


} // namespace repository
