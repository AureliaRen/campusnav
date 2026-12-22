#pragma once
// RoadRepository.h —— 道路表数据访问（全部参数化 SQL）
//
// 道路的折点存在 road_point 表里（按 seq 升序）。新增/修改道路时
// 道路行与折点行在同一个事务里写入，避免出现「路存在但折点不全」的中间态。
//
// 兼容性：旧库（v1）没有 road_point 表，读不到表时按「无折点」处理，
// 即道路退化为两端点的直线，程序照常可跑；写入时也跳过折点。

#include "model/Road.h"

#include <QSqlDatabase>
#include <QString>
#include <QVector>

namespace repository {

class RoadRepository {
public:
    explicit RoadRepository(QSqlDatabase db) : db_(std::move(db)) {}

    // 读取全部道路（联表带出端点名称，并装配折点，按编号升序）
    bool listAll(QVector<Road>* out, QString* err);

    // 新增道路（含折点，事务），成功时通过 newId 返回自增编号
    bool insert(const Road& r, int* newId, QString* err);

    // 修改道路（只允许改长度与端点；折点整体替换，事务）
    bool update(const Road& r, QString* err);

    // 删除道路（折点由外键 ON DELETE CASCADE 一并删除）
    bool remove(int roadId, QString* err);

    // 同一对地点之间是否已有道路（不计顺序；excludeId 用于编辑时排除自身）
    bool existsBetween(int placeAId, int placeBId, int excludeId,
                       bool* exists, QString* err);

private:
    QSqlDatabase db_;
    static Road readRow(const class QSqlQuery& q);
    static bool reportErr(const class QSqlQuery& q, const QString& what, QString* err);
    bool hasPointTable() const;
    // 用一组折点替换某条道路的全部折点（调用方负责事务）
    bool replacePoints(int roadId, const QVector<QPointF>& points, QString* err);
};


} // namespace repository
