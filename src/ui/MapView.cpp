#include "MapView.h"

#include <QFrame>
#include <QMouseEvent>
#include <QGraphicsScene>
#include <QGraphicsSceneHoverEvent>
#include <QGraphicsSceneMouseEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <QLineF>
#include <QPainterPath>
#include <QFontMetricsF>
#include <QStyleOptionGraphicsItem>
#include <QTextDocument>
#include <QPolygonF>
#include <QSet>

namespace ui {

namespace {
// 配色（现代浅色风格；起终点颜色之外另有文字标记）
const QColor kRoadColor(0xB6, 0xC0, 0xCC);        // 道路浅灰
const QColor kRoadRouteColor(0x1D, 0x4E, 0xD8);   // 路线高亮深蓝
const QColor kPlaceFill(0x3B, 0x82, 0xF6);        // 地点主蓝（比路线色浅一档，避免图例混淆）
const QColor kPlaceBorder(0xFF, 0xFF, 0xFF);      // 白色描边（光晕感，与道路分层）
const QColor kStartColor(0x16, 0xA3, 0x4A);       // 起点绿
const QColor kEndColor(0xEA, 0x58, 0x0C);         // 终点橙
constexpr qreal kPlaceRadius = 9.0;
constexpr qreal kCanvasW = 1000.0;
constexpr qreal kCanvasH = 700.0;
} // namespace

// ---------------- PlaceNode ----------------

void PlaceNode::mousePressEvent(QGraphicsSceneMouseEvent* event) {
    if (event->button() == Qt::LeftButton && onClick) {
        onClick(placeId_);
        event->accept();
        return;
    }
    QGraphicsEllipseItem::mousePressEvent(event);
}

void PlaceNode::hoverEnterEvent(QGraphicsSceneHoverEvent* event) {
    setScale(1.25);  // 只缩放不改颜色：与路线状态配色（起/终/途经）不冲突
    QGraphicsEllipseItem::hoverEnterEvent(event);
}

void PlaceNode::hoverLeaveEvent(QGraphicsSceneHoverEvent* event) {
    setScale(1.0);
    QGraphicsEllipseItem::hoverLeaveEvent(event);
}

const QPainterPath& PlaceLabel::outline() const {
    if (!outlineValid_) {
        const qreal margin = document()->documentMargin();  // 与文档排版对齐
        cachedOutline_ = QPainterPath();
        cachedOutline_.addText(margin, margin + QFontMetricsF(font()).ascent(), font(),
                               toPlainText());
        outlineValid_ = true;
    }
    return cachedOutline_;
}

void PlaceLabel::paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
                      QWidget* widget) {
    Q_UNUSED(option)
    Q_UNUSED(widget)
    // 不走基类的文档绘制：基类会给文字垫一层不透明的底色，垫在路线上时
    // 会把路线拦腰盖掉一截。这里只画字形：先描一圈白边，再填字色。
    // 抗锯齿由视图级 setRenderHint 统一开（MapView 构造函数），这里不再逐 item 重复设置。
    const QPainterPath& path = outline();
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(Qt::white, 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->drawPath(path);
    painter->setPen(Qt::NoPen);
    painter->setBrush(defaultTextColor());
    painter->drawPath(path);
}

// ---------------- MapView ----------------

MapView::MapView(QWidget* parent) : QGraphicsView(parent) {
    scene_ = new QGraphicsScene(this);
    // 逻辑画布 1000x700，四周留 30px 呼吸边距
    scene_->setSceneRect(-30, -30, kCanvasW + 60, kCanvasH + 60);
    setScene(scene_);

    setDragMode(ScrollHandDrag);                 // 拖动平移
    setTransformationAnchor(AnchorUnderMouse);   // 缩放锚点在鼠标处
    setRenderHint(QPainter::Antialiasing);
    // 滚动条常关：本视图靠拖动平移，不需要滚动条。
    // 用 AsNeeded 时 fitInView 会按「还没有滚动条」的视口算比例，随后滚动条出现
    // 把视口挤小，内容就被裁掉一截——自动聚焦时表现为「只装下一段路」。
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setBackgroundBrush(QColor(0xEE, 0xF2, 0xF7));

    // 左下角悬浮工具条：放大 / 缩小 / 恢复全图
    toolbar_ = new QFrame(this);
    toolbar_->setObjectName(QStringLiteral("mapToolbar"));
    auto* tbLayout = new QVBoxLayout(toolbar_);
    tbLayout->setContentsMargins(4, 4, 4, 4);
    tbLayout->setSpacing(4);
    auto addButton = [this, tbLayout](const QString& text, const QString& tip) {
        auto* btn = new QToolButton(toolbar_);
        btn->setText(text);
        btn->setToolTip(tip);
        btn->setFixedSize(30, 30);
        tbLayout->addWidget(btn);
        return btn;
    };
    QToolButton* zoomInBtn = addButton(QStringLiteral("+"), QStringLiteral("放大"));
    QToolButton* zoomOutBtn = addButton(QStringLiteral("−"), QStringLiteral("缩小"));
    QToolButton* fitBtn = addButton(QStringLiteral("⤢"), QStringLiteral("恢复全图视野"));
    connect(zoomInBtn, &QToolButton::clicked, this, [this]() { zoomIn(); });
    connect(zoomOutBtn, &QToolButton::clicked, this, [this]() { zoomOut(); });
    connect(fitBtn, &QToolButton::clicked, this, [this]() {
        fitFullView();
        emit viewAction(QStringLiteral("已恢复全图视野"));
    });
    toolbar_->adjustSize();
    repositionToolbar();
}

QVector<QPointF> MapView::polylineOf(const Road& r, const Place& a, const Place& b) {
    // 折点按 place_a -> place_b 方向存；若本道路的 A 端不是 place_a，
    // 就整体倒序，保证画出来的折线走向与数据库一致（否则几何会镜像）
    QVector<QPointF> pts;
    pts.reserve(r.points.size() + 2);
    pts.append(QPointF(a.posX, a.posY));
    if (a.id == r.placeAId) {
        for (const QPointF& p : r.points) pts.append(p);
    } else {
        for (int i = r.points.size() - 1; i >= 0; --i) pts.append(r.points.at(i));
    }
    pts.append(QPointF(b.posX, b.posY));
    return pts;
}

QPointF MapView::bestLabelPos(const Place& p, const QRectF& tb,
                              const QHash<int, QPointF>& placePoints,
                              const QVector<QPolygonF>& polylines,
                              const QVector<QRectF>& placed) const {
    const qreal gap = kPlaceRadius + 3.0;
    const qreal w = tb.width();
    const qreal h = tb.height();
    // 8 个候选方位：下、上、右、左、右下、左下、右上、左上
    const QPointF offsets[8] = {
        QPointF(-w / 2.0, gap),
        QPointF(-w / 2.0, -gap - h),
        QPointF(gap, -h / 2.0),
        QPointF(-gap - w, -h / 2.0),
        QPointF(gap * 0.7, gap * 0.7),
        QPointF(-gap * 0.7 - w, gap * 0.7),
        QPointF(gap * 0.7, -gap * 0.7 - h),
        QPointF(-gap * 0.7 - w, -gap * 0.7 - h),
    };

    // 候选方位边算边比，只保留当前最优：不再先攒 8 个再扫一遍（原来的两趟遍历）
    qreal bestScore = 0.0;
    QPointF bestPos;
    for (int k = 0; k < 8; ++k) {
        const QPointF cand(p.posX + offsets[k].x(), p.posY + offsets[k].y());
        const QRectF r(cand, tb.size());
        qreal score = 0.0;

        // 出画布：硬惩罚
        if (r.left() < 4.0 || r.right() > kCanvasW - 4.0 || r.top() < 4.0 ||
            r.bottom() > kCanvasH - 4.0) {
            score += 4000.0;
        }
        // 压住已放置的标签
        for (const QRectF& q : placed) {
            if (r.intersects(q)) score += 1200.0;
        }
        // 压住别的地点（跳过自己）
        for (auto it = placePoints.constBegin(); it != placePoints.constEnd(); ++it) {
            if (it.key() != p.id && r.contains(it.value())) score += 60.0;
        }
        // 压住道路折线：逐段判定（折线有中间折点，不能只看端点连线）
        const QLineF box[4] = {
            QLineF(r.topLeft(), r.topRight()), QLineF(r.topRight(), r.bottomRight()),
            QLineF(r.bottomRight(), r.bottomLeft()), QLineF(r.bottomLeft(), r.topLeft())};
        for (const QPolygonF& poly : polylines) {
            bool crossed = false;  // 一条道路无论穿几次只记一次
            for (int i = 0; i + 1 < poly.size() && !crossed; ++i) {
                const QLineF seg(poly.at(i), poly.at(i + 1));
                for (const QLineF& e : box) {
                    if (e.intersects(seg, nullptr) == QLineF::BoundedIntersection) {
                        score += 25.0;
                        crossed = true;
                        break;
                    }
                }
            }
        }
        // 同等条件下略偏好上下，读图更自然
        if (k == 0 || k == 1) score -= 1.0;
        if (k == 0 || score < bestScore) {
            bestScore = score;
            bestPos = cand;
        }
    }
    return bestPos;
}

void MapView::rebuild(const MapData& data) {
    clearRouteHighlight();
    scene_->clear();
    roadEdges_.clear();
    placeNodes_.clear();
    placedLabels_.clear();
    routeHalos_.clear();
    pickMarker_ = nullptr;   // scene_->clear() 已连同标记一起删掉，这里只清悬空指针
    flashRings_.clear();     // 同上：图元已随 scene_->clear() 销毁，只清指针

    // 画布边框（提示 1000x700 逻辑画布范围）
    scene_->addRect(QRectF(0, 0, kCanvasW, kCanvasH), QPen(QColor(0xDF, 0xE6, 0xEE), 1),
                    QBrush(Qt::white));

    // 标签避让要用的两组数据，整个 rebuild 只算一次：
    //   折线多边形（压线惩罚用）与地点坐标（压点惩罚用）。
    // 以前在 bestLabelPos 里对每个地点各重算一遍全部道路折线，30×52 = 1560 次。
    QVector<QPolygonF> polylines;
    polylines.reserve(data.roads.size());
    QHash<int, QPointF> placePoints;
    placePoints.reserve(data.places.size());

    // 先画道路（在下层），再画地点（在上层）
    for (const Road& r : data.roads) {
        const Place* a = data.findPlace(r.placeAId);
        const Place* b = data.findPlace(r.placeBId);
        if (!a || !b) continue;  // 防御：数据不一致时跳过，不让程序崩溃

        polylines.append(QPolygonF(polylineOf(r, *a, *b).toVector()));

        RoadEdge* edge = new RoadEdge(r.id, a->id, b->id);
        // 端点A -> 折点 -> 端点B 的折线路径；无折点时就是一条直线段
        QPainterPath path;
        const QVector<QPointF> pts = polylineOf(r, *a, *b);
        if (!pts.isEmpty()) {
            path.moveTo(pts.first());
            for (int i = 1; i < pts.size(); ++i) path.lineTo(pts.at(i));
        }
        edge->setPath(path);
        QPen pen(kRoadColor, 2.5);
        pen.setJoinStyle(Qt::RoundJoin);   // 折点处圆角，避免尖角毛刺
        pen.setCapStyle(Qt::RoundCap);
        edge->setPen(pen);
        edge->setToolTip(QStringLiteral("%1 — %2 ｜ %3 米").arg(a->name, b->name)
                             .arg(r.lengthM));
        scene_->addItem(edge);
        roadEdges_.append(edge);
    }

    // 地名标签字体：整个循环共用一份（原本每个地点都重新解析一次字族列表）
    QFont labelFont;
    labelFont.setFamilies({QStringLiteral("MiSans"), QStringLiteral("Noto Sans SC"),
                           QStringLiteral("Microsoft YaHei")});
    labelFont.setPointSize(10);

    for (const Place& p : data.places) {
        placePoints.insert(p.id, QPointF(p.posX, p.posY));
        PlaceNode* node = new PlaceNode(p.id);
        node->setRect(-kPlaceRadius, -kPlaceRadius, kPlaceRadius * 2, kPlaceRadius * 2);
        node->setPos(p.posX, p.posY);
        node->setBrush(kPlaceFill);
        node->setPen(QPen(kPlaceBorder, 2.0));
        node->setCursor(Qt::PointingHandCursor);
        node->setFlag(QGraphicsItem::ItemIsSelectable, false);
        node->setZValue(2);  // 圆点必须在路线之上，否则被粗线和光晕盖住
        node->setToolTip(QStringLiteral("%1（%2）").arg(p.name, p.category));
        node->onClick = [this](int id) { onPlaceNodeClicked(id); };
        scene_->addItem(node);
        placeNodes_.insert(p.id, node);

        auto* label = new PlaceLabel(p.name);
        label->setFont(labelFont);
        scene_->addItem(label);
        label->setDefaultTextColor(QColor(0x3A, 0x46, 0x55));
        label->setZValue(1.5);  // 地名在路线之上、圆点之下
        const QRectF tb = label->boundingRect();
        // 标签避让：在 8 个候选方位里挑与「已放标签 / 道路折线 / 画布边界」冲突最少的那个，
        // 避免文字压线、互相叠字（真实校园地名长短差别大，固定放下方必然重叠）
        label->setPos(bestLabelPos(p, tb, placePoints, polylines, placedLabels_));
        placedLabels_.append(QRectF(label->pos(), tb.size()));
    }
}

void MapView::onPlaceNodeClicked(int placeId) {
    emit placeClicked(placeId);
}

void MapView::highlightRoute(const QVector<int>& placeIds) {
    clearRouteHighlight();
    currentRoute_ = placeIds;
    applyRouteStyles();
    focusRoute();   // 查询完立刻缩放到整条路线，起终点分落视野两端
}

void MapView::clearRouteHighlight() {
    currentRoute_.clear();
    applyRouteStyles();
}

void MapView::applyRouteStyles() {
    const bool hasRoute = !currentRoute_.isEmpty();

    // 1) 道路配色：zValue 标记路线段（1）与普通道路（0），笔样式统一在 updateRoutePens 刷
    for (RoadEdge* edge : roadEdges_) {
        edge->setZValue(0);
    }
    if (hasRoute) {
        for (int i = 0; i + 1 < currentRoute_.size(); ++i) {
            const int a = currentRoute_.at(i);
            const int b = currentRoute_.at(i + 1);
            for (RoadEdge* edge : roadEdges_) {
                if ((edge->aId() == a && edge->bId() == b) ||
                    (edge->aId() == b && edge->bId() == a)) {
                    edge->setZValue(1);
                }
            }
        }
    }
    updateRoutePens();

    // 2) 清掉旧标记（removeItem 后所有权归还，必须 delete，否则泄漏）
    for (QGraphicsItem* m : routeMarkers_) {
        scene_->removeItem(m);
        delete m;
    }
    routeMarkers_.clear();

    // 3) 地点配色 + 起/终文字标记（不只靠颜色）
    // 只给用户选的起点、终点换色；路线中途经过的地点保持普通蓝点。
    // 原因：图以地点为顶点、道路只连地点与地点，一条路线必然会「经过」若干
    // 中间地点，那是算出来的不是用户选的——给它们换色会让人误以为多选了途经点。
    // 经过了哪些地点，由加粗路线本身和左侧的路线列表来表达。
    // 途经地点：填充色不变（仍是普通蓝点），描边换成**白色**并且加粗。
    // 白边在圆点外沿留出一圈空隙，把粗蓝线在这一点隔断——看上去就是线从
    // 圆点两侧「断开一截白」，圆点成了串在线上的一颗珠子。
    // （描边若用路线蓝，圆点和线糊成一片，交界处看不出停顿。）
    // 起点、终点同样加粗白边：线在端点收笔，白圈让端点从线上「浮」出来。
    // 一趟刷完：先统一回默认笔，再给路线上的地点加粗，最后给起终点换填充色。
    // （原本分三趟遍历同一个 QHash，每趟都要重新构造一次 QPen。）
    const QColor defaultFill = kPlaceFill;
    const QPen defaultPen(kPlaceBorder, 2.0);
    const QPen routePen(kPlaceBorder, 3.5);
    QSet<int> onRoute;
    if (hasRoute) {
        for (int pid : currentRoute_) onRoute.insert(pid);
    }
    for (auto it = placeNodes_.begin(); it != placeNodes_.end(); ++it) {
        const bool hit = hasRoute && onRoute.contains(it.key());
        // 先判终点：起点==终点（FR-43，0 米 0 段）时两者重合，原实现是「先刷起点绿、
        // 再刷终点橙」，橙色胜出；这里按「终点优先」保持同一结果。
        it.value()->setBrush(hit && it.key() == currentRoute_.back() ? kEndColor
                            : hit && it.key() == currentRoute_.front() ? kStartColor
                                                                      : defaultFill);
        it.value()->setPen(hit ? routePen : defaultPen);
    }
    if (!hasRoute) return;

    // 「起」「终」文字标记（上面 hasRoute 保证 currentRoute_ 非空，无需再判）
    {
        struct Marker { int pid; QString text; QColor color; };
        const Marker markers[] = {
            {currentRoute_.front(), QStringLiteral("起"), kStartColor},
            {currentRoute_.back(), QStringLiteral("终"), kEndColor},
        };
        // 字体只构造一次（原本两个标记各解析一遍字族列表）
        QFont tagFont;
        tagFont.setFamilies({QStringLiteral("MiSans"), QStringLiteral("Noto Sans SC"),
                             QStringLiteral("Microsoft YaHei")});
        tagFont.setPointSize(11);
        tagFont.setBold(true);
        for (const Marker& m : markers) {
            PlaceNode* node = placeNodes_.value(m.pid, nullptr);
            if (!node) continue;
            QGraphicsTextItem* tag = scene_->addText(m.text, tagFont);
            tag->setDefaultTextColor(m.color);
            tag->setPos(node->pos().x() + kPlaceRadius + 3.0,
                        node->pos().y() - kPlaceRadius - 14.0);
            tag->setZValue(3);
            routeMarkers_.append(tag);
        }
    }

    // 4) 不给标签自动让路。
    //    试过「对被路线压到的标签重挑 8 方位」，结果标签为了躲开粗线会跳到
    //    一两百米外的候选位，看上去像是贴到了隔壁建筑身上，比压线更难读。
    //    PlaceLabel 已经把文字画成「透明底 + 3px 白描边」，压住路线时白边把
    //    字和蓝线隔开，路线只是被一道细白线勒一下，不会像原来的不透明底色
    //    那样被整段切断——这个代价可以接受，标签位置必须老实待在自己地点旁边。
}

void MapView::updateRoutePens() {
    // 路线段 = 加粗实线 + 白色光晕，其余道路 = 细实线。
    // 不用虚线：路网本身就密，虚线被一个个路口切成碎点，可读性反而下降。
    //
    // 分层（z 值从小到大）：普通道路 0 < 路线光晕 0.5 < 蓝色路线 1 < 地名 1.5 < 地点圆点 2。
    // 光晕必须整体铺在所有蓝色线之下：如果每条路线段自己「先光晕后本色」，
    // 后画的那条会在路口用白边把前一条的蓝头切掉，路线就成了互不相连的小钩子。
    // 光晕又在圆点之下，所以旁路汇入路口时不会被白边截断。

    // 旧光晕清掉（removeItem 后所有权回到这里，必须 delete）
    for (QGraphicsPathItem* halo : routeHalos_) {
        scene_->removeItem(halo);
        delete halo;
    }
    routeHalos_.clear();

    for (RoadEdge* edge : roadEdges_) {
        if (edge->zValue() > 0.5) {
            QPen p(kRoadRouteColor, 5.5);
            p.setJoinStyle(Qt::RoundJoin);
            p.setCapStyle(Qt::RoundCap);
            edge->setPen(p);
            edge->setOnRoute(true);
            auto* halo = new QGraphicsPathItem(edge->path());
            QPen hp(Qt::white, 5.5 + 5.0);
            hp.setJoinStyle(Qt::RoundJoin);
            hp.setCapStyle(Qt::RoundCap);
            halo->setPen(hp);
            halo->setBrush(Qt::NoBrush);
            halo->setZValue(0.5);  // 普通道路之上、蓝色路线之下
            scene_->addItem(halo);
            routeHalos_.append(halo);
        } else {
            QPen p(kRoadColor, 2.5);
            p.setJoinStyle(Qt::RoundJoin);
            p.setCapStyle(Qt::RoundCap);
            edge->setPen(p);
            edge->setOnRoute(false);
        }
    }
}

void MapView::focusRoute() {
    // 路线查询完成后自动放大到「刚好装下整条路线」，起终点分落视野两端，
    // 中间细节看得清。范围 = 所有途经点 + 路线折线节点，再留 12% 余量。
    if (currentRoute_.isEmpty()) return;
    QRectF box;
    bool hasPt = false;   // 不能用 QRectF::isNull 判首点：0x0 矩形 isNull 恒真，会让每次 grow 覆盖前值
    auto grow = [&box, &hasPt](const QPointF& pt) {
        if (!hasPt) {
            box = QRectF(pt, QSizeF(0, 0));
            hasPt = true;
        } else {
            box.setLeft(qMin(box.left(), pt.x()));
            box.setRight(qMax(box.right(), pt.x()));
            box.setTop(qMin(box.top(), pt.y()));
            box.setBottom(qMax(box.bottom(), pt.y()));
        }
    };
    for (int pid : currentRoute_) {
        if (PlaceNode* node = placeNodes_.value(pid, nullptr)) grow(node->pos());
    }
    for (RoadEdge* edge : roadEdges_) {
        if (edge->onRoute()) {
            for (int i = 0; i < edge->path().elementCount(); ++i) {
                const auto el = edge->path().elementAt(i);
                grow(QPointF(el.x, el.y));
            }
        }
    }
    if (!hasPt) return;
    // 路线极短（起终点几乎重合）时给一个最小视野，避免无限放大到一片空白
    const qreal minSpan = 60.0;
    if (box.width() < minSpan) box.setWidth(minSpan);
    if (box.height() < minSpan) box.setHeight(minSpan);

    // 手算比例而不是 fitInView：需要「路线刚好铺满视口」这种可预期的结果。
    // 边距用**视口像素**给固定值，这样无论放大多少倍，「起」「终」文字标记和
    // 端点标签都还有地方放，起终点也就自然落在视野两侧。
    constexpr qreal kMarginPx = 64.0;
    const QSize vp = viewport()->size();
    const qreal availW = qMax<qreal>(1.0, vp.width() - 2 * kMarginPx);
    const qreal availH = qMax<qreal>(1.0, vp.height() - 2 * kMarginPx);
    qreal s = qMin(availW / box.width(), availH / box.height());
    s = qBound(0.25, s, 8.0);   // 与滚轮/按钮同一边界

    resetTransform();
    scale(s, s);
    centerOn(box.center());
}

void MapView::zoomIn() {
    if (transform().m11() < 8.0) scale(1.25, 1.25);  // 与滚轮同一边界钳制
}

void MapView::zoomOut() {
    if (transform().m11() > 0.25) scale(1.0 / 1.25, 1.0 / 1.25);
}

void MapView::repositionToolbar() {
    if (!toolbar_) return;
    toolbar_->move(12, height() - toolbar_->height() - 12);  // 贴左下角
}

void MapView::flashPlace(int placeId) {
    PlaceNode* node = placeNodes_.value(placeId, nullptr);
    if (!node) return;
    centerOn(node);
    // 标示圈 1.2 秒后自动移除，不在场景中残留
    QGraphicsEllipseItem* ring = new QGraphicsEllipseItem(nullptr);
    const qreal r = kPlaceRadius + 6.0;
    ring->setRect(-r, -r, r * 2, r * 2);
    ring->setPos(node->pos());
    ring->setPen(QPen(Qt::black, 2.0, Qt::DotLine));
    ring->setZValue(4);
    scene_->addItem(ring);
    flashRings_.append(ring);
    QTimer::singleShot(1200, this, [this, ring]() {
        // 用成员列表判存活：期间 rebuild 过则 scene_->clear() 已删掉它，
        // clear() 时也把列表清了，removeOne 返回 false，安全跳过。
        if (flashRings_.removeOne(ring)) {
            scene_->removeItem(ring);
            delete ring;
        }
    });
}

void MapView::fitFullView() {
    resetTransform();
    fitInView(scene_->sceneRect(), Qt::KeepAspectRatio);
}

void MapView::mousePressEvent(QMouseEvent* event) {
    pressViewPos_ = event->pos();
    QGraphicsView::mousePressEvent(event);   // 交给基类，ScrollHandDrag 需要它
}

void MapView::mouseReleaseEvent(QMouseEvent* event) {
    QGraphicsView::mouseReleaseEvent(event);
    if (!pickEnabled_ || event->button() != Qt::LeftButton) return;

    // 位移超过 4px 视为拖动平移，不取点（否则拖地图会顺手插一个坐标）
    const QPoint delta = event->pos() - pressViewPos_;
    if (delta.manhattanLength() > 4) return;

    const QPointF scenePos = mapToScene(event->pos());
    // 超出逻辑画布的点直接忽略（画布外没有意义，也不满足坐标约束）
    if (scenePos.x() < 0 || scenePos.x() > kCanvasW ||
        scenePos.y() < 0 || scenePos.y() > kCanvasH) {
        return;
    }
    showPickMarker(scenePos);
    emit sceneClicked(scenePos);
}

void MapView::showPickMarker(const QPointF& scenePos) {
    clearPickMarker();
    const qreal r = 13.0;
    QPainterPath path;
    path.addEllipse(scenePos, r, r);
    path.moveTo(scenePos.x() - r * 1.6, scenePos.y());
    path.lineTo(scenePos.x() + r * 1.6, scenePos.y());
    path.moveTo(scenePos.x(), scenePos.y() - r * 1.6);
    path.lineTo(scenePos.x(), scenePos.y() + r * 1.6);
    pickMarker_ = scene_->addPath(path, QPen(QColor(0xD3, 0x2F, 0x2F), 2.2));
    pickMarker_->setZValue(3.0);   // 压在地点圆点（2）之上，取点时不被遮住
    pickMarker_->setAcceptedMouseButtons(Qt::NoButton);
}

void MapView::clearPickMarker() {
    if (pickMarker_) {
        scene_->removeItem(pickMarker_);
        delete pickMarker_;
        pickMarker_ = nullptr;
    }
}

void MapView::wheelEvent(QWheelEvent* event) {
    const int dy = event->angleDelta().y();
    if (dy == 0) {  // 纯横向滚动（倾斜滚轮/触摸板横滑）不做缩放
        event->ignore();
        return;
    }
    const double factor = dy > 0 ? 1.15 : 1.0 / 1.15;
    const qreal current = transform().m11();
    if ((factor > 1.0 && current < 8.0) || (factor < 1.0 && current > 0.25)) {
        scale(factor, factor);
    }
    event->accept();
}

void MapView::resizeEvent(QResizeEvent* event) {
    QGraphicsView::resizeEvent(event);
    repositionToolbar();  // 工具条始终贴左下角
    if (firstShow_ && !placeNodes_.isEmpty()) {
        fitFullView();   // 首次显示时自动适配全图
        firstShow_ = false;
    }
}

} // namespace ui
