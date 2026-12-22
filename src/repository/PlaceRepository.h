#pragma once
// PlaceRepository.h —— 地点表数据访问（全部参数化 SQL）
//
// 删除地点时，关联道路在同一事务中一并删除（课程业务规则）。

#include "model/Place.h"

#include <QSqlDatabase>
#include <QString>
#include <QVector>

namespace repository {

class PlaceRepository {
public:
    explicit PlaceRepository(QSqlDatabase db) : db_(std::move(db)) {}

    // 读取全部地点（按编号升序）。失败返回 false 并填 err。
    bool listAll(QVector<Place>* out, QString* err);

    // 新增地点，成功时通过 newId 返回自增编号
    bool insert(const Place& p, int* newId, QString* err);

    // 修改地点（编号不可改）
    bool update(const Place& p, QString* err);

    // 事务删除：先删关联道路，再删地点本身
    bool removeCascade(int placeId, QString* err);

    // 名称是否已存在（excludeId 用于编辑时排除自身）
    bool nameExists(const QString& name, int excludeId, bool* exists, QString* err);

private:
    QSqlDatabase db_;
    static Place readRow(const class QSqlQuery& q);
    static bool reportErr(const class QSqlQuery& q, const QString& what, QString* err);
};


} // namespace repository
