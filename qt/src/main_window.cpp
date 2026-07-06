#include "main_window.hpp"
#include "api_client.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QHeaderView>
#include <QJsonArray>
#include <QFont>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , apiClient_(new ApiClient(this))
{
    setupUi();
    connect(apiClient_, &ApiClient::recommendationsReady, this, &MainWindow::onDataReady);
    connect(apiClient_, &ApiClient::errorOccurred, this, &MainWindow::onError);
}

void MainWindow::setupUi() {
    setWindowTitle("Recommender — Lab9");
    setMinimumSize(780, 560);

    setStyleSheet(R"(
        QMainWindow { background-color: #1a1b2e; }
        QWidget#central { background-color: #1a1b2e; }
        QLabel { color: #e0e0e0; }
        QLabel#title { font-size: 20px; font-weight: bold; color: #ffffff; }
        QLabel#subtitle { font-size: 13px; color: #8888aa; }
        QLabel#cardTitle { font-size: 11px; color: #8888aa; }
        QLabel#cardValue { font-size: 22px; font-weight: bold; color: #ffffff; }
        QPushButton#refresh {
            background-color: #6c5ce7; color: white; border: none;
            border-radius: 8px; padding: 8px 20px; font-size: 13px; font-weight: bold;
        }
        QPushButton#refresh:hover { background-color: #7c6cf7; }
        QPushButton#refresh:pressed { background-color: #5c4cd7; }
        QPushButton#refresh:disabled { background-color: #3a3b5e; color: #666688; }
        QTableWidget {
            background-color: #222340; border: 1px solid #2a2b4e; border-radius: 10px;
            gridline-color: #2a2b4e; color: #e0e0e0; font-size: 13px;
            selection-background-color: #3a3b6e; alternate-background-color: #1e1f38;
        }
        QTableWidget::item { padding: 8px; border-bottom: 1px solid #2a2b4e; }
        QHeaderView::section {
            background-color: #1e1f38; color: #8888aa; font-size: 12px;
            font-weight: bold; padding: 8px; border: none; border-bottom: 2px solid #6c5ce7;
        }
        QLabel#status {
            font-size: 12px; color: #6c5ce7; background-color: #222340;
            border-radius: 8px; padding: 8px 12px;
        }
        QFrame#weatherCard {
            background-color: #222340; border-radius: 12px; border: 1px solid #2a2b4e;
        }
    )");

    auto* central = new QWidget(this);
    central->setObjectName("central");
    setCentralWidget(central);
    auto* mainLayout = new QVBoxLayout(central);
    mainLayout->setSpacing(14);
    mainLayout->setContentsMargins(20, 20, 20, 20);

    auto* topRow = new QHBoxLayout();
    auto* titleBlock = new QVBoxLayout();
    auto* titleLabel = new QLabel("Recommender");
    titleLabel->setObjectName("title");
    locationLabel_ = new QLabel("Press \"Update\" to detect your location");
    locationLabel_->setObjectName("subtitle");
    titleBlock->addWidget(titleLabel);
    titleBlock->addWidget(locationLabel_);
    titleBlock->setSpacing(2);

    refreshButton_ = new QPushButton("Update");
    refreshButton_->setObjectName("refresh");
    refreshButton_->setFixedSize(110, 36);
    connect(refreshButton_, &QPushButton::clicked, this, &MainWindow::onRefreshClicked);

    topRow->addLayout(titleBlock);
    topRow->addStretch();
    topRow->addWidget(refreshButton_);
    mainLayout->addLayout(topRow);

    auto* weatherGrid = new QGridLayout();
    weatherGrid->setSpacing(10);

    QString colors[] = {"#e74c3c", "#3498db", "#2ecc71", "#f39c12"};
    QString titles[] = {"Temperature", "Wind", "Condition", "Places found"};
    QLabel** labels[] = {&tempLabel_, &windLabel_, &conditionLabel_, &countLabel_};

    for (int i = 0; i < 4; ++i) {
        auto* frame = new QFrame();
        frame->setObjectName("weatherCard");
        frame->setMinimumHeight(80);
        auto* layout = new QVBoxLayout(frame);
        layout->setContentsMargins(14, 10, 14, 10);
        layout->setSpacing(4);

        auto* indicator = new QFrame();
        indicator->setFixedSize(32, 4);
        indicator->setStyleSheet(
            QString("background-color: %1; border-radius: 2px;").arg(colors[i]));

        auto* titleLbl = new QLabel(titles[i]);
        titleLbl->setObjectName("cardTitle");

        *labels[i] = new QLabel("—");
        (*labels[i])->setObjectName("cardValue");

        layout->addWidget(indicator);
        layout->addWidget(titleLbl);
        layout->addWidget(*labels[i]);
        weatherGrid->addWidget(frame, 0, i);
    }
    mainLayout->addLayout(weatherGrid);

    placesTable_ = new QTableWidget(0, 4);
    placesTable_->setHorizontalHeaderLabels({"Name", "Category", "Address", "Distance"});
    placesTable_->horizontalHeader()->setStretchLastSection(true);
    placesTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    placesTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    placesTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    placesTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    placesTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    placesTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    placesTable_->verticalHeader()->setVisible(false);
    placesTable_->setShowGrid(false);
    placesTable_->setAlternatingRowColors(true);
    mainLayout->addWidget(placesTable_, 1);

    statusLabel_ = new QLabel("DAG idle — press Update to start");
    statusLabel_->setObjectName("status");
    mainLayout->addWidget(statusLabel_);
}

void MainWindow::onRefreshClicked() {
    refreshButton_->setEnabled(false);
    statusLabel_->setText("Executing DAG: ip-api → coords → {weather ∥ places} → filter → distances ...");
    apiClient_->fetchRecommendations();
}

void MainWindow::onDataReady(const QJsonObject& data) {
    refreshButton_->setEnabled(true);

    auto loc = data["location"].toObject();
    locationLabel_->setText(
        QString("%1°N, %2°E")
            .arg(loc["lat"].toDouble(), 0, 'f', 4)
            .arg(loc["lon"].toDouble(), 0, 'f', 4));

    auto weather = data["weather"].toObject();
    tempLabel_->setText(QString("%1 °C").arg(weather["temperature"].toDouble(), 0, 'f', 1));
    windLabel_->setText(QString("%1 km/h").arg(weather["wind_speed"].toDouble(), 0, 'f', 1));

    QString condition = weather["condition"].toString();
    if (!condition.isEmpty()) condition[0] = condition[0].toUpper();
    conditionLabel_->setText(condition);

    auto places = data["places"].toArray();
    countLabel_->setText(QString::number(places.size()));

    placesTable_->setRowCount(places.size());
    for (int i = 0; i < places.size(); ++i) {
        auto p = places[i].toObject();

        auto* nameItem = new QTableWidgetItem(p["name"].toString());
        nameItem->setForeground(QColor("#ffffff"));
        QFont nameFont;
        nameFont.setBold(true);
        nameItem->setFont(nameFont);

        QString category = p["category"].toString();
        auto* catItem = new QTableWidgetItem(category);
        if (category == "restaurant")
            catItem->setForeground(QColor("#e74c3c"));
        else if (category == "cafe")
            catItem->setForeground(QColor("#2ecc71"));
        else if (category == "museum" || category == "gallery")
            catItem->setForeground(QColor("#9b59b6"));
        else if (category == "cinema" || category == "theatre")
            catItem->setForeground(QColor("#3498db"));
        else
            catItem->setForeground(QColor("#f39c12"));

        auto* addrItem = new QTableWidgetItem(p["address"].toString());
        addrItem->setForeground(QColor("#8888aa"));

        int dist = p["distance_m"].toInt();
        QString distText = dist >= 1000
            ? QString("%1 km").arg(dist / 1000.0, 0, 'f', 1)
            : QString("%1 m").arg(dist);
        auto* distItem = new QTableWidgetItem(distText);
        distItem->setForeground(QColor("#6c5ce7"));
        distItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QFont distFont;
        distFont.setBold(true);
        distItem->setFont(distFont);

        placesTable_->setItem(i, 0, nameItem);
        placesTable_->setItem(i, 1, catItem);
        placesTable_->setItem(i, 2, addrItem);
        placesTable_->setItem(i, 3, distItem);
    }

    statusLabel_->setText("DAG complete: 5/5 nodes | ip-api → coords → {weather ∥ places} → filter → distances");
    statusLabel_->setStyleSheet(
        "font-size: 12px; color: #2ecc71; background-color: #1a2e1a;"
        "border-radius: 8px; padding: 8px 12px;");
}

void MainWindow::onError(const QString& msg) {
    refreshButton_->setEnabled(true);
    statusLabel_->setText("Error: " + msg);
    statusLabel_->setStyleSheet(
        "font-size: 12px; color: #e74c3c; background-color: #2a1a1a;"
        "border-radius: 8px; padding: 8px 12px;");
}