#pragma once
// Place.h —— 地点（图顶点）业务模型

#include <QString>
#include <QStringList>

// 地点类别（课程规定五类）
namespace PlaceCategory {
inline const QStringList kAll = {
    QStringLiteral("教学"),
    QStringLiteral("生活"),
    QStringLiteral("运动"),
    QStringLiteral("出入口"),
    QStringLiteral("其他"),
};
}

// 校区（本工程支持两个校区；两校区道路网互不相连，按校区分图计算）
namespace Campus {
inline const QStringList kAll = {
    QStringLiteral("东校区"),
    QStringLiteral("西校区"),
};
inline const QString kDefault = QStringLiteral("东校区");

// 画布比例尺（米/像素）。由 seed 生成脚本按 OSM 投影参数一次性量定：
// 东校区 1.6714、西校区 1.2578。自动连线的吸附半径与「新增道路」的长度估算
// 必须用同一套数值，所以放在模型层做单一真源，不允许多处硬编码。
inline double metersPerPixel(const QString& campus) {
    return campus == QStringLiteral("西校区") ? 1.2578 : 1.6714;
}
}

struct Place {
    int id = 0;              // 编号：系统生成，唯一，新增后不可修改
    QString name;            // 名称：必填，去首尾空格后非空，不允许重名
    QString campus;          // 校区：东校区/西校区，决定该地点属于哪张图
    QString category;        // 类别：教学/生活/运动/出入口/其他
    QString description;     // 简介：选填
    double posX = 0.0;       // 地图坐标 X：必填，逻辑画布 1000x700 内
    double posY = 0.0;       // 地图坐标 Y：必填

    bool isValidPosition() const {
        return posX >= 0.0 && posX <= 1000.0 && posY >= 0.0 && posY <= 700.0;
    }
};
