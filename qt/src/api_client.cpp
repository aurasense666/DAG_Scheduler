#include "api_client.hpp"

#include <QNetworkReply>
#include <QJsonDocument>

ApiClient::ApiClient(QObject* parent)
    : QObject(parent)
    , manager_(new QNetworkAccessManager(this))
{}

void ApiClient::fetchRecommendations() {
    QNetworkRequest req(QUrl("http://localhost:8080/recommend"));
    auto* reply = manager_->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit errorOccurred(reply->errorString());
            return;
        }
        auto doc = QJsonDocument::fromJson(reply->readAll());
        if (!doc.isObject()) {
            emit errorOccurred("Invalid JSON response");
            return;
        }
        emit recommendationsReady(doc.object());
    });
}