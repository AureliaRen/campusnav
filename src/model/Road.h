#pragma once
// Road.h —— 道路（无向带权边）业务模型

#include <QPointF>
#include <QString>
#include <QVector>

struct Road {
    int id = 0;              // 编号：系统生成，唯一
    int placeAId = 0;        // 端点 A（数据库规范化保证 placeAId < placeBId）
    int placeBId = 0;        // 端点 B（A-B 与 B-A 视为同一条道路，只存一次）
    int lengthM = 0;         // 长度：米，正整数

    // 中间折点（不含两端地点本身），按 place_a -> place_b 方向排列。
    // 空表示这条路就是两端点之间的直线（管理员手工新建的道路即如此）。
    // 折点来自真实路网节点，画出来是沿校园真实道路走的折线。
    QVector<QPointF> points;

    // 端点名称（查询时联表带出，仅供界面显示，不参与存储）
    QString nameA;
    QString nameB;

    bool connects(int placeId) const { return placeAId == placeId || placeBId == placeId; }
    int otherEnd(int placeId) const { return placeAId == placeId ? placeBId : placeAId; }
};
