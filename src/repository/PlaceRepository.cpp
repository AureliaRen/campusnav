#include "PlaceRepository.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace repository {

namespace {
// 旧库（v1）的 place 表没有 campus 列。campus_app 账号没有 ALTER 权限，
// 所以这里做一次探测：有列就用列，没有列就把全部地点归到默认校区，
// 让程序在未升级的库上照样能跑（只是暂时只能看到东校区一个校区）。
bool hasCampusColumn(QSqlDatabase db) {
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM information_schema.COLUMNS "
        "WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'place' AND COLUMN_NAME = 'campus'"));
    if (!q.exec() || !q.next()) return false;
    return q.value(0).toInt() > 0;
}
} // namespace

Place PlaceRepository::readRow(const QSqlQuery& q) {
    Place p;
    p.id = q.value(0).toInt();
    p.name = q.value(1).toString();
    p.campus = q.value(2).toString();
    p.category = q.value(3).toString();
    p.description = q.value(4).toString();
    p.posX = q.value(5).toDouble();
    p.posY = q.value(6).toDouble();
    return p;
}

bool PlaceRepository::reportErr(const QSqlQuery& q, const QString& what, QString* err) {
    if (err) {
        *err = what + QStringLiteral("：") + q.lastError().text();
    }
    return false;
}

bool PlaceRepository::listAll(QVector<Place>* out, QString* err) {
    out->clear();
    const bool withCampus = hasCampusColumn(db_);
    QSqlQuery q(db_);
    if (withCampus) {
        q.prepare(QStringLiteral(
            "SELECT id, name, campus, category, description, pos_x, pos_y "
            "FROM place ORDER BY campus ASC, id ASC"));
    } else {
        // 降级：无 campus 列时全部地点视为默认校区。用占位符而不是把值拼进 SQL，
        // 与「全部参数化」的口径保持一致（顺序：prepare -> addBindValue -> exec）。
        q.prepare(QStringLiteral(
            "SELECT id, name, ? AS campus, category, description, pos_x, pos_y "
            "FROM place ORDER BY id ASC"));
        q.addBindValue(Campus::kDefault);
    }
    if (!q.exec()) return reportErr(q, QStringLiteral("读取地点列表失败"), err);
    while (q.next()) {
        out->append(readRow(q));
    }
    return true;
}

bool PlaceRepository::insert(const Place& p, int* newId, QString* err) {
    QSqlQuery q(db_);
    if (hasCampusColumn(db_)) {
        q.prepare(QStringLiteral(
            "INSERT INTO place (name, campus, category, description, pos_x, pos_y) "
            "VALUES (?, ?, ?, ?, ?, ?)"));
        q.addBindValue(p.name);
        q.addBindValue(p.campus);
    } else {
        q.prepare(QStringLiteral(
            "INSERT INTO place (name, category, description, pos_x, pos_y) "
            "VALUES (?, ?, ?, ?, ?)"));
        q.addBindValue(p.name);
    }
    q.addBindValue(p.category);
    q.addBindValue(p.description);
    q.addBindValue(p.posX);
    q.addBindValue(p.posY);
    if (!q.exec()) return reportErr(q, QStringLiteral("新增地点失败"), err);
    if (newId) *newId = q.lastInsertId().toInt();
    return true;
}

bool PlaceRepository::update(const Place& p, QString* err) {
    QSqlQuery q(db_);
    const bool withCampus = hasCampusColumn(db_);
    if (withCampus) {
        q.prepare(QStringLiteral(
            "UPDATE place SET name = ?, campus = ?, category = ?, description = ?, "
            "pos_x = ?, pos_y = ? WHERE id = ?"));
        q.addBindValue(p.name);
        q.addBindValue(p.campus);
    } else {
        q.prepare(QStringLiteral(
            "UPDATE place SET name = ?, category = ?, description = ?, "
            "pos_x = ?, pos_y = ? WHERE id = ?"));
        q.addBindValue(p.name);
    }
    q.addBindValue(p.category);
    q.addBindValue(p.description);
    q.addBindValue(p.posX);
    q.addBindValue(p.posY);
    q.addBindValue(p.id);
    if (!q.exec()) return reportErr(q, QStringLiteral("修改地点失败"), err);
    if (q.numRowsAffected() <= 0) {
        if (err) *err = QStringLiteral("修改地点失败：目标地点不存在（0 行受影响）");
        return false;
    }
    return true;
}

bool PlaceRepository::removeCascade(int placeId, QString* err) {
    QSqlQuery q(db_);
    if (!db_.transaction()) {
        if (err) *err = QStringLiteral("无法开启数据库事务：") + db_.lastError().text();
        return false;
    }
    q.prepare(QStringLiteral("DELETE FROM road WHERE place_a = ? OR place_b = ?"));
    q.addBindValue(placeId);
    q.addBindValue(placeId);
    if (!q.exec()) {
        reportErr(q, QStringLiteral("删除关联道路失败"), err);
        db_.rollback();
        return false;
    }
    q.prepare(QStringLiteral("DELETE FROM place WHERE id = ?"));
    q.addBindValue(placeId);
    if (!q.exec()) {
        reportErr(q, QStringLiteral("删除地点失败"), err);
        db_.rollback();
        return false;
    }
    if (!db_.commit()) {
        if (err) *err = QStringLiteral("提交事务失败：") + db_.lastError().text();
        db_.rollback();
        return false;
    }
    return true;
}

bool PlaceRepository::nameExists(const QString& name, int excludeId,
                                 bool* exists, QString* err) {
    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM place WHERE name = ? AND id <> ?"));
    q.addBindValue(name);
    q.addBindValue(excludeId);
    if (!q.exec()) return reportErr(q, QStringLiteral("检查重名失败"), err);
    *exists = q.next() && q.value(0).toInt() > 0;
    return true;
}


} // namespace repository