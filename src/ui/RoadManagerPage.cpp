#include "RoadManagerPage.h"

#include "RoadDialog.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace ui {

RoadManagerPage::RoadManagerPage(QWidget* parent) : QWidget(parent) {
    addBtn_ = new QPushButton(QStringLiteral("新增道路"), this);
    addBtn_->setObjectName(QStringLiteral("primaryButton"));
    editBtn_ = new QPushButton(QStringLiteral("修改"), this);
    deleteBtn_ = new QPushButton(QStringLiteral("删除"), this);
    deleteBtn_->setObjectName(QStringLiteral("dangerButton"));

    table_ = new QTableWidget(this);
    table_->setColumnCount(4);
    table_->setHorizontalHeaderLabels({QStringLiteral("编号"), QStringLiteral("端点 A"),
                                       QStringLiteral("端点 B"), QStringLiteral("长度（米）")});
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->verticalHeader()->setVisible(false);

    auto* btnRow = new QHBoxLayout;
    btnRow->addWidget(addBtn_);
    btnRow->addWidget(editBtn_);
    btnRow->addWidget(deleteBtn_);
    btnRow->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addLayout(btnRow);
    layout->addWidget(table_, 1);

    connect(addBtn_, &QPushButton::clicked, this, &RoadManagerPage::onAdd);
    connect(editBtn_, &QPushButton::clicked, this, &RoadManagerPage::onEdit);
    table_->setAlternatingRowColors(true);  // 隔行底色（样式表里的 alternate-background-color 靠它才生效）
    connect(table_, &QTableWidget::doubleClicked, this, &RoadManagerPage::onEdit);  // 双击行=修改
    connect(deleteBtn_, &QPushButton::clicked, this, &RoadManagerPage::onDelete);

    setAdminMode(false);
}

void RoadManagerPage::refresh(const MapData& data) {
    data_ = data;
    reloadTable();
}

void RoadManagerPage::setAdminMode(bool admin) {
    adminMode_ = admin;
    addBtn_->setEnabled(admin);
    editBtn_->setEnabled(admin);
    deleteBtn_->setEnabled(admin);
    if (!admin) {
        table_->clearSelection();
    }
}

void RoadManagerPage::reloadTable() {
    table_->setRowCount(0);
    for (const Road& r : data_.roads) {
        const int row = table_->rowCount();
        table_->insertRow(row);
        auto* idItem = new QTableWidgetItem(QString::number(r.id));
        idItem->setData(Qt::UserRole, r.id);
        table_->setItem(row, 0, idItem);
        table_->setItem(row, 1, new QTableWidgetItem(r.nameA));
        table_->setItem(row, 2, new QTableWidgetItem(r.nameB));
        table_->setItem(row, 3, new QTableWidgetItem(QString::number(r.lengthM)));
    }
    table_->resizeColumnsToContents();  // 列宽自适应内容（最后一列仍拉伸占满）
}

const Road* RoadManagerPage::selectedRoad() const {
    const int row = table_->currentRow();
    if (row < 0) return nullptr;
    const QTableWidgetItem* item = table_->item(row, 0);
    if (!item) return nullptr;
    const int roadId = item->data(Qt::UserRole).toInt();
    for (const Road& r : data_.roads) {
        if (r.id == roadId) return &r;
    }
    return nullptr;
}

void RoadManagerPage::onAdd() {
    if (data_.places.size() < 2) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("至少需要两个地点才能新建道路。"));
        return;
    }
    RoadDialog dlg(RoadDialog::Add, Road{}, data_.places, this);
    if (dlg.exec() == QDialog::Accepted) {
        emit requestAddRoad(dlg.road());
    }
}

void RoadManagerPage::onEdit() {
    if (!adminMode_) return;  // 双击路径不经过禁用按钮，UI 层同样要拦
    const Road* r = selectedRoad();
    if (!r) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先在表格中选中一条道路再修改。"));
        return;
    }
    RoadDialog dlg(RoadDialog::Edit, *r, data_.places, this);
    if (dlg.exec() == QDialog::Accepted) {
        emit requestUpdateRoad(dlg.road());
    }
}

void RoadManagerPage::onDelete() {
    const Road* r = selectedRoad();
    if (!r) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先在表格中选中一条道路再删除。"));
        return;
    }
    const auto answer = QMessageBox::warning(
        this, QStringLiteral("确认删除"),
        QStringLiteral("确定删除道路「%1 — %2」吗？").arg(r->nameA, r->nameB),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer == QMessageBox::Yes) {
        emit requestDeleteRoad(r->id);
    }
}

} // namespace ui
