#include "PlaceManagerPage.h"

#include "PlaceDialog.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace ui {

namespace {
constexpr int kColCount = 7;
} // namespace

PlaceManagerPage::PlaceManagerPage(QWidget* parent) : QWidget(parent) {
    filterEdit_ = new QLineEdit(this);
    filterEdit_->setPlaceholderText(QStringLiteral("按名称筛选…"));

    addBtn_ = new QPushButton(QStringLiteral("新增地点"), this);
    addBtn_->setObjectName(QStringLiteral("primaryButton"));
    editBtn_ = new QPushButton(QStringLiteral("修改"), this);
    deleteBtn_ = new QPushButton(QStringLiteral("删除"), this);
    deleteBtn_->setObjectName(QStringLiteral("dangerButton"));

    table_ = new QTableWidget(this);
    table_->setColumnCount(kColCount);
    table_->setHorizontalHeaderLabels({QStringLiteral("编号"), QStringLiteral("名称"),
                                       QStringLiteral("校区"), QStringLiteral("类别"),
                                       QStringLiteral("坐标X"), QStringLiteral("坐标Y"),
                                       QStringLiteral("简介")});
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->verticalHeader()->setVisible(false);
    table_->setAlternatingRowColors(true);  // 隔行底色（样式表里的 alternate-background-color 靠它才生效）

    auto* btnRow = new QHBoxLayout;
    btnRow->addWidget(addBtn_);
    btnRow->addWidget(editBtn_);
    btnRow->addWidget(deleteBtn_);
    btnRow->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addWidget(filterEdit_);
    layout->addLayout(btnRow);
    layout->addWidget(table_, 1);

    connect(addBtn_, &QPushButton::clicked, this, &PlaceManagerPage::onAdd);
    connect(editBtn_, &QPushButton::clicked, this, &PlaceManagerPage::onEdit);
    connect(deleteBtn_, &QPushButton::clicked, this, &PlaceManagerPage::onDelete);
    connect(filterEdit_, &QLineEdit::textChanged, this, &PlaceManagerPage::onFilterChanged);
    connect(table_, &QTableWidget::doubleClicked, this, &PlaceManagerPage::onEdit);  // 双击行=修改

    setAdminMode(false);
}

void PlaceManagerPage::refresh(const MapData& data) {
    data_ = data;
    reloadTable(currentFilter_);
}

void PlaceManagerPage::setAdminMode(bool admin) {
    adminMode_ = admin;
    addBtn_->setEnabled(admin);
    editBtn_->setEnabled(admin);
    deleteBtn_->setEnabled(admin);
    if (!admin) {
        table_->clearSelection();
    }
}

void PlaceManagerPage::reloadTable(const QString& filter) {
    table_->setRowCount(0);
    for (const Place& p : data_.places) {
        if (!filter.isEmpty() && !p.name.contains(filter, Qt::CaseInsensitive)) {
            continue;
        }
        const int row = table_->rowCount();
        table_->insertRow(row);
        auto* idItem = new QTableWidgetItem(QString::number(p.id));
        idItem->setData(Qt::UserRole, p.id);
        table_->setItem(row, 0, idItem);
        table_->setItem(row, 1, new QTableWidgetItem(p.name));
        table_->setItem(row, 2, new QTableWidgetItem(p.campus));
        table_->setItem(row, 3, new QTableWidgetItem(p.category));
        table_->setItem(row, 4, new QTableWidgetItem(QString::number(p.posX)));
        table_->setItem(row, 5, new QTableWidgetItem(QString::number(p.posY)));
        table_->setItem(row, 6, new QTableWidgetItem(p.description));
    }
    table_->resizeColumnsToContents();  // 列宽自适应内容（最后一列仍拉伸占满）
}

const Place* PlaceManagerPage::selectedPlace() const {
    const int row = table_->currentRow();
    if (row < 0) return nullptr;
    const QTableWidgetItem* item = table_->item(row, 0);
    if (!item) return nullptr;
    return data_.findPlace(item->data(Qt::UserRole).toInt());
}

void PlaceManagerPage::onAdd() {
    PlaceDialog dlg(PlaceDialog::Add, Place{}, data_, this);
    if (dlg.exec() == QDialog::Accepted) {
        emit requestAddPlace(dlg.place(), dlg.autoConnect());
    }
}

void PlaceManagerPage::onEdit() {
    if (!adminMode_) return;  // 双击路径不经过禁用按钮，UI 层同样要拦
    const Place* p = selectedPlace();
    if (!p) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先在表格中选中一个地点再修改。"));
        return;
    }
    PlaceDialog dlg(PlaceDialog::Edit, *p, data_, this);
    if (dlg.exec() == QDialog::Accepted) {
        emit requestUpdatePlace(dlg.place());
    }
}

void PlaceManagerPage::onDelete() {
    const Place* p = selectedPlace();
    if (!p) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先在表格中选中一个地点再删除。"));
        return;
    }

    // 二次确认，并说明将删除的关联道路数量（课程规则）
    const int roadCount = data_.roadCountOf(p->id);
    const auto answer = QMessageBox::warning(
        this, QStringLiteral("确认删除"),
        QStringLiteral("确定删除地点「%1」吗？\n将同时删除其关联的 %2 条道路。")
            .arg(p->name)
            .arg(roadCount),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer == QMessageBox::Yes) {
        emit requestDeletePlace(p->id);
    }
    // 取消时数据保持不变，无需处理
}

void PlaceManagerPage::onFilterChanged(const QString& text) {
    currentFilter_ = text.trimmed();
    reloadTable(currentFilter_);
}

} // namespace ui