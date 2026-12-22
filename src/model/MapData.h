#pragma once
// MapData.h —— 校园地图数据集合（内存态：地点 + 道路 + 索引）
//
// 职责边界：数据库负责持久化；本类是数据库成功读取后的内存快照，
// 供地图绘制与图算法重建使用。所有写操作先落库成功，再同步到这里。
//
// 多校区：places/roads 保存全部校区；filteredByCampus() 生成单校区子集，
// 供地图绘制与 Dijkstra 建图使用（各校区道路网互不相连，混在一起算没有意义）。

#include <QHash>
#include <QSet>
#include <QVector>

#include "Place.h"
#include "Road.h"

class MapData {
public:
    QVector<Place> places;
    QVector<Road> roads;

    // 重建两个索引：编号 -> 地点，编号 -> 关联道路数。
    // 道路度数顺带算出来，是为了避免 roadCountOf 每次都全表扫一遍道路——
    // 自动连入路网时它被放在「遍历全部地点」的循环里，O(地点 × 道路)。
    void rebuildIndex() {
        placeById_.clear();
        roadDeg_.clear();
        for (const Place& p : places) placeById_.insert(p.id, p);
        for (const Road& r : roads) {
            roadDeg_[r.placeAId] += 1;
            roadDeg_[r.placeBId] += 1;
        }
    }

    const Place* findPlace(int id) const {
        auto it = placeById_.constFind(id);
        return it == placeById_.constEnd() ? nullptr : &it.value();
    }

    // 地点关联的道路数（删除确认时需要提示）。查索引，O(1)。
    int roadCountOf(int placeId) const { return roadDeg_.value(placeId, 0); }

    // 某校区的子集：只保留该校区的地点，以及两端都在该校区内的道路。
    // 用于地图绘制与建图；campus 为空时返回全部数据。
    MapData filteredByCampus(const QString& campus) const {
        MapData sub;
        if (campus.isEmpty()) {
            sub = *this;
            return sub;
        }
        QSet<int> keep;   // 纯集合语义
        for (const Place& p : places) {
            if (p.campus == campus) {
                sub.places.append(p);
                keep.insert(p.id);
            }
        }
        for (const Road& r : roads) {
            if (keep.contains(r.placeAId) && keep.contains(r.placeBId)) {
                sub.roads.append(r);
            }
        }
        sub.rebuildIndex();
        return sub;
    }

    // 各校区地点数量（界面下拉框显示「东校区(30)」这类标签）
    QHash<QString, int> campusCounts() const {
        QHash<QString, int> counts;
        for (const Place& p : places) counts[p.campus] += 1;
        return counts;
    }

private:
    QHash<int, Place> placeById_;
    QHash<int, int> roadDeg_;   // 地点编号 -> 关联道路数（rebuildIndex 时统计）
};
