#pragma once

#include <QMainWindow>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QJsonObject>

class ApiClient;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void onRefreshClicked();
    void onDataReady(const QJsonObject& data);
    void onError(const QString& msg);

private:
    void setupUi();

    ApiClient* apiClient_;
    QLabel* locationLabel_;
    QLabel* tempLabel_;
    QLabel* windLabel_;
    QLabel* conditionLabel_;
    QLabel* countLabel_;
    QTableWidget* placesTable_;
    QLabel* statusLabel_;
    QPushButton* refreshButton_;
};