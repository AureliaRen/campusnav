#pragma once
// MapView.h —— 校园二维示意图（QGraphicsView + QGraphicsScene）
//
// 功能（课程 3.5 节）：
//   - 按数据库坐标绘制地点（节点+名称）与道路（折线走向）；
//   - 鼠标点击地点发信号显示详情；
//   - 滚轮缩放、拖动平移、一键恢复全图视野；
//   - 路线高亮：路线段加粗实线 + 白色光晕（不用虚线，密集路网里虚线会碎）；
//     只有用户选的起点/终点换色，并加「起」「终」文字标记（不只靠颜色）；
//     路线经过的中间地点保持普通配色（它们不是用户选的）；
//     查询完成后自动把视野缩放到刚好装下整条路线；道路悬停显示长度 tooltip。
//
// 道路几何：每条道路按「端点A -> 折点（road_point，seq 升序）-> 端点B」
// 画成 QPainterPath 折线，反映校园真实道路的走向；没有折点的道路
// （管理员手工新建）退化为两端点之间的直线。

#include "model/MapData.h"

#include <QGraphicsEllipseItem>
#include <QGraphicsPathItem>
#include <QGraphicsTextItem>
#include <QGraphicsView>
#include <QHash>
#include <QPainterPath>
#include <QPoint>
#include <QPolygonF>
#include <QRectF>
#include <QTimer>
#include <QVector>

#include <functional>

class QGraphicsScene;
class QWidget;

namespace ui {

// 地点节点：圆点，点击回调宿主；悬停轻微放大给出可点击反馈
class PlaceNode : public QGraphicsEllipseItem {
public:
    PlaceNode(int placeId, QGraphicsItem* parent = nullptr)
        : QGraphicsEllipseItem(parent), placeId_(placeId) {
        setAcceptHoverEvents(true);
    }
    int placeId() const { return placeId_; }

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent* event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent* event) override;

public:
    std::function<void(int)> onClick;  // 由 MapView 注入

private:
    int placeId_;
};

// 地名标签：透明底 + 白色描边。QGraphicsTextItem 默认会给文字垫一块不透明底色，
// 垫在路线上时会把路线拦腰盖掉一截；这里改成不垫底、只给字形描一圈白边，
// 字压在道路上时照样读得清，路线也不会被截断。
class PlaceLabel : public QGraphicsTextItem {
public:
    using QGraphicsTextItem::QGraphicsTextItem;

protected:
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
               QWidget* widget) override;

private:
    // 字形轮廓只提取一次：文字与字体在 rebuild 之后不再变化，没有失效需求。
    // 原来每次 paint 都重做一遍 addText，拖拽平移时 30 个标签每帧各算一次。
    const QPainterPath& outline() const;
    mutable QPainterPath cachedOutline_;
    mutable bool outlineValid_ = false;
};

// 道路折线：悬停显示「端点名 — 端点名 ｜ 长度」，路径即该道路的真实走向
class RoadEdge : public QGraphicsPathItem {
public:
    RoadEdge(int roadId, int aId, int bId, QGraphicsItem* parent = nullptr)
        : QGraphicsPathItem(parent), roadId_(roadId), aId_(aId), bId_(bId) {
        setAcceptHoverEvents(true);
    }
    int roadId() const { return roadId_; }
    int aId() const { return aId_; }
    int bId() const { return bId_; }

    // 这条道路是否属于当前高亮路线。路线段的白色光晕不在这里画，
    // 而是由 MapView 统一铺在最底层（见 updateRoutePens）：逐条「先光晕后本色」
    // 会让后画的那条的光晕把先画的那条的本色在路口处切掉一截，路线看着断成一节节。
    void setOnRoute(bool on) { onRoute_ = on; }
    bool onRoute() const { return onRoute_; }

private:
    int roadId_;
    int aId_;
    int bId_;
    bool onRoute_ = false;
};

class MapView : public QGraphicsView {
    Q_OBJECT
public:
    explicit MapView(QWidget* parent = nullptr);

    // 按 MapData 全量重建场景（数据库快照 -> 图形）
    void rebuild(const MapData& data);

    // 高亮一条路线（地点编号序列，起 -> 终）
    void highlightRoute(const QVector<int>& placeIds);

    // 清除路线高亮
    void clearRouteHighlight();

    // 居中并短暂闪烁某个地点（搜索结果点击定位用）
    void flashPlace(int placeId);

    // 一键恢复全图视野
    void fitFullView();

    // 取点模式：开启后，左键点在图上（不是拖动平移）就发 sceneClicked，
    // 供「新增地点时在地图上取坐标」使用；关闭则回到普通浏览行为。
    void setPickMode(bool on) { pickEnabled_ = on; }
    // 在图上画一个红色十字标记（取点预览），传无效坐标则清除
    void showPickMarker(const QPointF& scenePos);
    void clearPickMarker();

    // 以当前视野为中心缩放一级（悬浮工具条用，带与滚轮一致的边界钳制）
    void zoomIn();
    void zoomOut();

signals:
    void placeClicked(int placeId);
    // 取点模式下的空白点击：返回场景坐标（逻辑画布 0~1000 / 0~700）
    void sceneClicked(const QPointF& scenePos);
    void viewAction(const QString& text);  // 工具条动作说明 -> 状态栏

protected:
    void wheelEvent(QWheelEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    // 取点判定：按下与抬起几乎同一点（位移 <= 4px）才算「点击」，
    // 否则是拖动平移，不能误当成取点。
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    void onPlaceNodeClicked(int placeId);
    // 标签避让：在 8 个候选方位（下/上/右/左/右下/左下/右上/左上）里边算分边取最优，
    // 返回得分最小的位置。polylines 由 rebuild() 一次算好传进来——以前每次调用都
    // 把整个校区的道路重新展开成折线，30 地点 × 52 道路 = 1560 次纯白算。
    QPointF bestLabelPos(const Place& p, const QRectF& tb,
                         const QHash<int, QPointF>& placePoints,
                         const QVector<QPolygonF>& polylines,
                         const QVector<QRectF>& placed) const;
    // 一条道路的完整折线（端点A + 折点 + 端点B），标签避让与绘制共用
    static QVector<QPointF> polylineOf(const Road& r, const Place& a, const Place& b);
    void applyRouteStyles();
    void updateRoutePens();   // 只刷新道路笔（路线段粗实线 + 光晕），不动标记
    void focusRoute();        // 把视野缩放到刚好装下当前路线（起终点落在视野两端）
    void repositionToolbar(); // 悬浮工具条贴左下角

    QGraphicsScene* scene_ = nullptr;
    QList<RoadEdge*> roadEdges_;
    QHash<int, PlaceNode*> placeNodes_;
    QVector<QRectF> placedLabels_;   // rebuild 时已放置的标签矩形（避让用）
    QList<QGraphicsItem*> routeMarkers_;   // 「起」「终」文字标记 + 途经点白环（清路线时一并删）
    // 路线光晕：所有路线段的白色宽描边，整体压在普通道路之上、蓝色路线之下。
    // 必须和蓝色线分两层画，否则路口处会互相切白口。
    QList<QGraphicsPathItem*> routeHalos_;
    QVector<int> currentRoute_;
    bool firstShow_ = true;

    QWidget* toolbar_ = nullptr;  // 地图左下角悬浮工具条（+/−/⤢）

    // 取点模式（新增地点时在地图上点坐标用）
    bool pickEnabled_ = false;
    QPoint pressViewPos_;                 // 按下位置（视口像素），用于区分点击与拖动
    QGraphicsPathItem* pickMarker_ = nullptr;  // 取点预览标记（红圈+十字）

    // 闪烁标示圈（flashPlace）。用成员列表持有而不是让定时器拿裸指针判存活：
    // 1.2 秒内若发生 rebuild()，场景已把旧圈删掉，新圈极可能分配到同一地址，
    // 「指针还在容器里」就成了假阳性，结果是旧定时器删掉新图元（双删）。
    QList<QGraphicsEllipseItem*> flashRings_;
};

} // namespace ui
