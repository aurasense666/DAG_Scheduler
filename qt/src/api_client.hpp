#pragma once

#include <QObject>
#include <QNetworkAccessManager>
#include <QJsonObject>
#include <QJsonArray>

class ApiClient : public QObject {
    Q_OBJECT
public:
    explicit ApiClient(QObject* parent = nullptr);
    void fetchRecommendations();

signals:
    void recommendationsReady(const QJsonObject& data);
    void errorOccurred(const QString& msg);

private:
    QNetworkAccessManager* manager_;
};