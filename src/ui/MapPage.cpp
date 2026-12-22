#include "MapPage.h"

#include "MapView.h"

#include <QColor>
#include <QComboBox>
#include <QHash>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>


namespace ui {

MapPage::MapPage(QWidget* parent) : QWidget(parent) {
    // ---------- 左侧操作区 ----------
    auto* campusTitle = new QLabel(QStringLiteral("校区"), this);
    campusTitle->setObjectName(QStringLiteral("panelTitle"));
    campusCombo_ = new QComboBox(this);
    campusCombo_->setToolTip(QStringLiteral("两个校区道路网互不相连，按校区分别查询路线"));

    auto* searchTitle = new QLabel(QStringLiteral("地点搜索"), this);
    searchTitle->setObjectName(QStringLiteral("panelTitle"));

    searchEdit_ = new QLineEdit(this);
    searchEdit_->setPlaceholderText(QStringLiteral("输入地点名称搜索…"));
    searchEdit_->setClearButtonEnabled(true);            // 一键清空
    connect(searchEdit_, &QLineEdit::returnPressed, this,
            [this]() { onQueryRoute(); });               // 回车即查路线

    searchList_ = new QListWidget(this);
    searchList_->setMaximumHeight(130);
    searchList_->hide();  // 有匹配结果才显示

    auto* queryForm = new QFormLayout;
    startCombo_ = new QComboBox(this);
    endCombo_ = new QComboBox(this);
    queryForm->addRow(QStringLiteral("起点："), startCombo_);
    queryForm->addRow(QStringLiteral("终点："), endCombo_);

    queryBtn_ = new QPushButton(QStringLiteral("查询路线"), this);
    queryBtn_->setObjectName(QStringLiteral("primaryButton"));
    clearBtn_ = new QPushButton(QStringLiteral("清除路线"), this);
    swapBtn_ = new QPushButton(QStringLiteral("⇄ 交换"), this);
    swapBtn_->setToolTip(QStringLiteral("交换起点与终点"));
    // 左面板宽度有限：查询/清除为主操作一行，交换占半行；全图/缩放已移至地图悬浮工具条
    auto* btnRow = new QHBoxLayout;
    btnRow->addWidget(queryBtn_, 1);
    btnRow->addWidget(clearBtn_, 1);
    auto* btnRow2 = new QHBoxLayout;
    btnRow2->addWidget(swapBtn_, 1);
    auto* btnCol = new QVBoxLayout;
    btnCol->addLayout(btnRow);
    btnCol->addLayout(btnRow2);

    auto* resultTitle = new QLabel(QStringLiteral("路线结果 / 地点详情"), this);
    resultTitle->setObjectName(QStringLiteral("panelTitle"));

    routeList_ = new QListWidget(this);
    resultSummary_ = new QLabel(QStringLiteral("选择起终点查询最短路线；点击地图上的地点可查看详情。"), this);
    resultSummary_->setWordWrap(true);
    resultSummary_->setAlignment(Qt::AlignTop | Qt::AlignLeft);

    // 详情面板的快捷操作：把当前查看的地点设为起/终点（课程 3.6 地图选点）
    asStartBtn_ = new QPushButton(QStringLiteral("设为起点"), this);
    asEndBtn_ = new QPushButton(QStringLiteral("设为终点"), this);
    asStartBtn_->hide();
    asEndBtn_->hide();

    auto* leftLayout = new QVBoxLayout;
    leftLayout->addWidget(campusTitle);
    leftLayout->addWidget(campusCombo_);
    leftLayout->addSpacing(6);
    leftLayout->addWidget(searchTitle);
    leftLayout->addWidget(searchEdit_);
    leftLayout->addWidget(searchList_);
    leftLayout->addSpacing(6);
    leftLayout->addLayout(queryForm);
    leftLayout->addLayout(btnCol);
    leftLayout->addSpacing(6);
    leftLayout->addWidget(resultTitle);
    leftLayout->addWidget(routeList_, 1);
    leftLayout->addWidget(resultSummary_);
    auto* detailBtnRow = new QHBoxLayout;
    detailBtnRow->addWidget(asStartBtn_);
    detailBtnRow->addWidget(asEndBtn_);
    leftLayout->addLayout(detailBtnRow);

    auto* leftPanel = new QWidget(this);
    leftPanel->setObjectName(QStringLiteral("leftPanel"));
    leftPanel->setFixedWidth(290);
    leftPanel->setLayout(leftLayout);

    // ---------- 中央地图 ----------
    mapView_ = new MapView(this);
    connect(mapView_, &MapView::placeClicked, this, &MapPage::showPlaceDetails);

    // ---------- 右侧图例（颜色块 + 文字，不只靠颜色区分） ----------
    auto* legend = new QWidget(this);
    legend->setObjectName(QStringLiteral("legend"));
    auto* legendLayout = new QVBoxLayout(legend);
    legendLayout->setContentsMargins(10, 10, 10, 10);
    legendLayout->setSpacing(6);
    auto addRow = [legendLayout](const QColor& c, const QString& text) {
        auto* row = new QHBoxLayout;
        auto* swatch = new QFrame;
        swatch->setFixedSize(14, 14);
        swatch->setStyleSheet(
            QStringLiteral("background:%1;border-radius:4px;border:1px solid #C4CDD6;")
                .arg(c.name()));
        auto* lbl = new QLabel(text);
        row->addWidget(swatch);
        row->addWidget(lbl);
        row->addStretch();
        legendLayout->addLayout(row);
    };
    // 与 MapView.cpp 顶部色常量保持一致
    addRow(QColor(0x3B, 0x82, 0xF6), QStringLiteral("普通地点"));
    addRow(QColor(0x16, 0xA3, 0x4A), QStringLiteral("起点（标「起」）"));
    addRow(QColor(0xEA, 0x58, 0x0C), QStringLiteral("终点（标「终」）"));
    addRow(QColor(0x1D, 0x4E, 0xD8), QStringLiteral("最短路线"));
    addRow(QColor(0xB6, 0xC0, 0xCC), QStringLiteral("道路（悬停看长度）"));
    legendLayout->addStretch();

    auto* mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(8, 8, 8, 8);
    mainLayout->addWidget(leftPanel);
    mainLayout->addWidget(mapView_, 1);
    mainLayout->addWidget(legend);
    setLayout(mainLayout);

    // ---------- 信号 ----------
    connect(campusCombo_, &QComboBox::currentTextChanged, this, &MapPage::onCampusChanged);
    connect(queryBtn_, &QPushButton::clicked, this, &MapPage::onQueryRoute);
    connect(clearBtn_, &QPushButton::clicked, this, &MapPage::onClearRoute);
    connect(searchEdit_, &QLineEdit::textChanged, this, &MapPage::onSearchTextChanged);
    connect(searchList_, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        onSearchResultClicked(item->data(Qt::UserRole).toInt());
    });
    // 途经点列表点击定位：地图居中并闪现该地点
    connect(routeList_, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        mapView_->flashPlace(item->data(Qt::UserRole).toInt());
    });
    // 交换起终点
    connect(swapBtn_, &QPushButton::clicked, this, [this]() {
        const int s = startCombo_->currentIndex();
        startCombo_->setCurrentIndex(endCombo_->currentIndex());
        endCombo_->setCurrentIndex(s);
        emit statusMessage(QStringLiteral("已交换起点与终点"));
    });
    // 地图悬浮工具条动作说明 -> 状态栏
    connect(mapView_, &MapView::viewAction, this, &MapPage::statusMessage);
    // 详情面板：地图选点设为起/终点（课程 3.6「下拉框或地图选择」）
    connect(asStartBtn_, &QPushButton::clicked, this, [this]() {
        const QVariant id = asStartBtn_->property("placeId");
        int idx = startCombo_->findData(id);
        if (idx >= 0) {
            startCombo_->setCurrentIndex(idx);
            emit statusMessage(QStringLiteral("已将「%1」设为起点").arg(startCombo_->currentText()));
        }
    });
    connect(asEndBtn_, &QPushButton::clicked, this, [this]() {
        const QVariant id = asEndBtn_->property("placeId");
        int idx = endCombo_->findData(id);
        if (idx >= 0) {
            endCombo_->setCurrentIndex(idx);
            emit statusMessage(QStringLiteral("已将「%1」设为终点").arg(endCombo_->currentText()));
        }
    });
}

void MapPage::refresh(const MapData& data) {
    data_ = data;

    // 重建校区下拉框（保留当前选择；首次进入默认 Campus::kDefault）
    const QString keep = currentCampus_.isEmpty() ? Campus::kDefault : currentCampus_;
    const QHash<QString, int> counts = data_.campusCounts();
    const QSignalBlocker blocker(campusCombo_);
    campusCombo_->clear();
    for (const QString& c : Campus::kAll) {
        if (counts.value(c) <= 0) continue;
        campusCombo_->addItem(QStringLiteral("%1（%2 个地点）").arg(c).arg(counts.value(c)), c);
    }
    // 兜底：kAll 之外的校区值
    for (auto it = counts.constBegin(); it != counts.constEnd(); ++it) {
        if (!Campus::kAll.contains(it.key())) {
            campusCombo_->addItem(QStringLiteral("%1（%2 个地点）").arg(it.key()).arg(it.value()),
                                  it.key());
        }
    }
    int idx = campusCombo_->findData(keep);
    if (idx < 0 && campusCombo_->count() > 0) idx = 0;
    campusCombo_->setCurrentIndex(idx);
    currentCampus_ = campusCombo_->count() > 0 ? campusCombo_->currentData().toString() : QString();

    applyCampus(currentCampus_);
    invalidateRoute();
}

void MapPage::applyCampus(const QString& campus) {
    // 切校区/刷新共用的三段式：过滤数据 -> 整张图重画 -> 起终点下拉重填。
    // 原本 refresh 与 onCampusChanged 各写一份，改一处漏一处的隐患。
    current_ = data_.filteredByCampus(campus);
    mapView_->rebuild(current_);
    repopulateCombos();
}

void MapPage::onCampusChanged() {
    if (campusCombo_->count() <= 0) return;
    const QString campus = campusCombo_->currentData().toString();
    if (campus == currentCampus_ && !current_.places.isEmpty()) return;
    currentCampus_ = campus;
    applyCampus(campus);               // 切校区：整张图重画，旧路线自然失效
    routeList_->clear();
    resultSummary_->setText(QStringLiteral("已切换到%1校区，共 %2 个地点、%3 条道路。")
                                .arg(campus)
                                .arg(current_.places.size())
                                .arg(current_.roads.size()));
    emit statusMessage(QStringLiteral("已切换到%1校区").arg(campus));
}

void MapPage::repopulateCombos() {
    const int keepStart = startCombo_->currentData().toInt();
    const int keepEnd = endCombo_->currentData().toInt();

    startCombo_->clear();
    endCombo_->clear();
    for (const Place& p : current_.places) {
        startCombo_->addItem(p.name, p.id);
        endCombo_->addItem(p.name, p.id);
    }
    if (startCombo_->count() > 0) {
        startCombo_->setCurrentIndex(-1);
        endCombo_->setCurrentIndex(-1);
        int i = startCombo_->findData(keepStart);
        if (i >= 0) startCombo_->setCurrentIndex(i);
        i = endCombo_->findData(keepEnd);
        if (i >= 0) endCombo_->setCurrentIndex(i);
    }
}

void MapPage::invalidateRoute() {
    mapView_->clearRouteHighlight();
    routeList_->clear();
    resultSummary_->setText(
        QStringLiteral("地点或道路已变化，旧路线已清除，请重新查询。"));
    emit statusMessage(QStringLiteral("地图数据已更新，请重新查询路线"));
}

void MapPage::onQueryRoute() {
    const QVariant startVar = startCombo_->currentData();
    const QVariant endVar = endCombo_->currentData();

    // 特殊情况 1：未选择完整的起点和终点
    if (!startVar.isValid() || !endVar.isValid()) {
        routeList_->clear();
        mapView_->clearRouteHighlight();
        resultSummary_->setText(QStringLiteral("请先补全起点与终点再查询。"));
        emit statusMessage(QStringLiteral("查询被拒绝：起点或终点未选择"));
        return;
    }

    const graph::PathResult r = routeFn_(startVar.toInt(), endVar.toInt());

    // 特殊情况 2：两个地点不连通
    if (!r.reachable) {
        routeList_->clear();
        mapView_->clearRouteHighlight();  // 清除旧路线残留
        resultSummary_->setText(QStringLiteral("暂无可达路线。"));
        emit statusMessage(QStringLiteral("查询完成：两地点之间暂无可达路线"));
        return;
    }

    // 正常展示：途经地点、总距离、道路段数（含起点=终点时 0 米 0 段）
    routeList_->clear();
    auto segLen = [this](int aId, int bId) -> int {
        // 相邻两站之间的道路长度（地图数据里端点顺序双向匹配）
        for (const Road& rd : data_.roads) {
            if ((rd.placeAId == aId && rd.placeBId == bId) ||
                (rd.placeAId == bId && rd.placeBId == aId)) {
                return rd.lengthM;
            }
        }
        return -1;  // 理论不会发生：图即由这些道路构建
    };
    for (int i = 0; i < r.placeIds.size(); ++i) {
        const Place* p = data_.findPlace(r.placeIds.at(i));
        const QString name = p ? p->name : QStringLiteral("未知地点(%1)").arg(r.placeIds.at(i));
        QString text;
        if (i == 0) {
            text = QStringLiteral("[起] %1").arg(name);
        } else {
            const QString tag =
                (i == r.placeIds.size() - 1) ? QStringLiteral("[终]") : QStringLiteral("%1.").arg(i);
            const int len = segLen(r.placeIds.at(i - 1), r.placeIds.at(i));
            text = len >= 0 ? QStringLiteral("%1 %2 · + %3 米").arg(tag, name).arg(len)
                            : QStringLiteral("%1 %2").arg(tag, name);
        }
        auto* item = new QListWidgetItem(text, routeList_);
        item->setData(Qt::UserRole, r.placeIds.at(i));  // 点击定位用
    }
    // 「途经 N 个地点」写明中间地点是路线经过的、不是用户选的，和地图上只有起终点换色相对应
    resultSummary_->setText(QStringLiteral("总距离：%1 米\n经过道路：%2 段（途经 %3 个地点）")
                                .arg(r.totalDistance)
                                .arg(r.roadSegments())
                                .arg(qMax(0, static_cast<int>(r.placeIds.size()) - 2)));
    mapView_->highlightRoute(QVector<int>(r.placeIds.cbegin(), r.placeIds.cend()));
    emit statusMessage(QStringLiteral("查询成功：总距离 %1 米").arg(r.totalDistance));
}

void MapPage::onClearRoute() {
    mapView_->clearRouteHighlight();
    routeList_->clear();
    resultSummary_->setText(QStringLiteral("已清除当前路线高亮。"));
    emit statusMessage(QStringLiteral("已清除路线"));
}

void MapPage::onSearchTextChanged(const QString& text) {
    searchList_->clear();
    const QString keyword = text.trimmed();
    if (keyword.isEmpty()) {
        searchList_->hide();
        return;
    }
    int matches = 0;
    // 搜索范围为当前校区（切换校区后不会搜出别处的地点）
    for (const Place& p : current_.places) {
        if (p.name.contains(keyword, Qt::CaseInsensitive)) {
            auto* item = new QListWidgetItem(
                QStringLiteral("%1（%2）").arg(p.name, p.category), searchList_);
            item->setData(Qt::UserRole, p.id);
            ++matches;
        }
    }
    searchList_->setVisible(matches > 0);
}

void MapPage::onSearchResultClicked(int placeId) {
    mapView_->flashPlace(placeId);
    showPlaceDetails(placeId);
    searchList_->hide();
    searchEdit_->clear();
}

void MapPage::showPlaceDetails(int placeId) {
    const Place* p = data_.findPlace(placeId);
    if (!p) return;
    const int roadCount = data_.roadCountOf(placeId);
    routeList_->clear();
    resultSummary_->setText(QStringLiteral(
        "【%1】\n校区：%2\n类别：%3\n坐标：(%4, %5)\n关联道路：%6 条%7")
        .arg(p->name, p->campus, p->category)
        .arg(p->posX)
        .arg(p->posY)
        .arg(roadCount)
        .arg(p->description.isEmpty()
                 ? QString()
                 : QStringLiteral("\n简介：%1").arg(p->description)));
    // 快捷选点按钮跟随当前查看的地点
    asStartBtn_->setProperty("placeId", placeId);
    asEndBtn_->setProperty("placeId", placeId);
    asStartBtn_->show();
    asEndBtn_->show();
}

} // namespace ui