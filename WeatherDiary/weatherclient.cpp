#include "weatherclient.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QStandardPaths>
#include <QUrl>
#include <QUrlQuery>

namespace {
    constexpr int kTimeoutMs = 15000;
    const char kTagGeocoding[] = "geocoding";
    const char kTagWeather[] = "weather";

    QString fileKeyForCity(const QString& city)
    {
        QString result = city.toLower().trimmed();
        for (QChar& symbol : result) {
            if (!symbol.isLetterOrNumber())
                symbol = QLatin1Char('_');
        }
        return result;
    }
} // namespace

WeatherClient::WeatherClient(QObject* parent)
    : QObject(parent)
    , m_manager(new QNetworkAccessManager(this))
{
    connect(m_manager, &QNetworkAccessManager::finished,
        this, &WeatherClient::onFinished);
}

QString WeatherClient::cacheDirectory()
{
    const QString dir =
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .filePath(QStringLiteral("cache"));
    QDir().mkpath(dir);
    return dir;
}

QString WeatherClient::cachePathFor(const QString& city)
{
    return QDir(cacheDirectory()).filePath(fileKeyForCity(city) + QStringLiteral(".json"));
}

QNetworkRequest WeatherClient::makeRequest(const QUrl& url, const QString& tag) const
{
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "WeatherDiary/1.0 (educational project)");
    request.setRawHeader("Accept", "application/json");
    request.setTransferTimeout(kTimeoutMs);
    request.setAttribute(QNetworkRequest::User, tag);
    return request;
}

void WeatherClient::requestWeather(const QString& city)
{
    if (city.trimmed().isEmpty()) {
        emit requestFailed(QStringLiteral("Название города пустое"));
        return;
    }
    if (m_pending) {
        m_pending->abort();
        m_pending = nullptr;
    }
    m_requestedCity = city.trimmed();
    startGeocoding(m_requestedCity);
}

void WeatherClient::startGeocoding(const QString& city)
{
    emit stageChanged(QStringLiteral("Поиск города..."));
    emit logLine(QStringLiteral("[GEO] поиск: %1").arg(city));

    QUrl url(QStringLiteral("https://geocoding-api.open-meteo.com/v1/search"));
    QUrlQuery query;
    query.addQueryItem("name", city);
    query.addQueryItem("count", "1");
    query.addQueryItem("language", "ru");
    query.addQueryItem("format", "json");
    url.setQuery(query);

    m_pending = m_manager->get(makeRequest(url, QString::fromLatin1(kTagGeocoding)));
}

void WeatherClient::startWeather(const Place& place)
{
    emit stageChanged(QStringLiteral("Запрос погоды для %1...").arg(place.display()));
    emit logLine(QStringLiteral("[WX] координаты: %1, %2")
        .arg(place.latitude).arg(place.longitude));

    QUrl url(QStringLiteral("https://api.open-meteo.com/v1/forecast"));
    QUrlQuery query;
    query.addQueryItem("latitude", QString::number(place.latitude, 'f', 4));
    query.addQueryItem("longitude", QString::number(place.longitude, 'f', 4));
    query.addQueryItem("current",
        "temperature_2m,relative_humidity_2m,apparent_temperature,"
        "is_day,weather_code,pressure_msl,wind_speed_10m");
    query.addQueryItem("wind_speed_unit", "ms");
    query.addQueryItem("timezone", "auto");
    url.setQuery(query);

    m_place = place;
    m_pending = m_manager->get(makeRequest(url, QString::fromLatin1(kTagWeather)));
}

void WeatherClient::onFinished(QNetworkReply* reply)
{
    const QString tag = reply->request().attribute(QNetworkRequest::User).toString();
    const QByteArray body = reply->readAll();
    const QNetworkReply::NetworkError netError = reply->error();
    const QString netErrorText = reply->errorString();
    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    reply->deleteLater();
    m_pending = nullptr;

    if (netError == QNetworkReply::OperationCanceledError) {
        emit logLine(QStringLiteral("[NET] запрос отменён"));
        return;
    }
    if (netError != QNetworkReply::NoError) {
        const QString message = QStringLiteral("Сетевая ошибка: %1").arg(netErrorText);
        emit logLine(QStringLiteral("[NET-ERROR] %1").arg(message));
        emit requestFailed(message);
        return;
    }
    if (httpStatus >= 400) {
        const QString message = QStringLiteral("HTTP %1 от сервера").arg(httpStatus);
        emit logLine(QStringLiteral("[HTTP-ERROR] %1").arg(message));
        emit requestFailed(message);
        return;
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        const QString message = QStringLiteral("Ответ не является ожидаемым JSON: %1")
            .arg(parseError.errorString());
        emit logLine(QStringLiteral("[JSON-ERROR] %1").arg(message));
        emit requestFailed(message);
        return;
    }

    const QJsonObject root = document.object();

    if (tag == QLatin1String(kTagGeocoding)) {
        QString error;
        const Place place = Place::fromSearchJson(root, &error);
        if (!place.valid) {
            emit logLine(QStringLiteral("[GEO-ERROR] %1").arg(error));
            emit requestFailed(error);
            return;
        }
        emit logLine(QStringLiteral("[GEO] найдено: %1 (%2, %3)")
            .arg(place.display()).arg(place.latitude).arg(place.longitude));
        startWeather(place);
        return;
    }

    if (tag == QLatin1String(kTagWeather)) {
        QString error;
        const WeatherData data = WeatherData::fromApiJson(root, m_place, &error);
        if (!data.valid) {
            emit logLine(QStringLiteral("[WX-ERROR] %1").arg(error));
            emit requestFailed(error);
            return;
        }
        saveToCache(m_requestedCity, root, m_place);
        emit logLine(QStringLiteral("[WX] %1").arg(data.summary()));
        emit weatherReceived(data, false);
        return;
    }

    emit logLine(QStringLiteral("[DROP] неизвестная метка запроса: %1").arg(tag));
}

void WeatherClient::saveToCache(const QString& city, const QJsonObject& payload,
    const Place& place)
{
    QJsonObject cache;
    cache[QStringLiteral("savedAt")] = QDateTime::currentDateTime().toString(Qt::ISODate);
    cache[QStringLiteral("city")] = city;
    cache[QStringLiteral("place")] = QJsonObject{
        {QStringLiteral("name"), place.name},
        {QStringLiteral("country"), place.country},
        {QStringLiteral("region"), place.region},
        {QStringLiteral("lat"), place.latitude},
        {QStringLiteral("lon"), place.longitude}
    };
    cache[QStringLiteral("payload")] = payload;

    QFile file(cachePathFor(city));
    if (!file.open(QIODevice::WriteOnly)) {
        emit logLine(QStringLiteral("[CACHE] не удалось сохранить: %1").arg(file.errorString()));
        return;
    }
    file.write(QJsonDocument(cache).toJson(QJsonDocument::Indented));
    file.close();
    emit logLine(QStringLiteral("[CACHE] сохранено: %1").arg(file.fileName()));
}

bool WeatherClient::loadFromCache(const QString& city, WeatherData* data, QString* error,
    QDateTime* savedAt)
{
    QFile file(cachePathFor(city));
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("Кэш для города «%1» отсутствует").arg(city);
        return false;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        if (error)
            *error = QStringLiteral("Файл кэша повреждён");
        return false;
    }
    const QJsonObject root = doc.object();
    const QJsonObject payload = root.value(QStringLiteral("payload")).toObject();
    const QJsonObject placeObj = root.value(QStringLiteral("place")).toObject();

    Place place;
    place.name = placeObj.value(QStringLiteral("name")).toString();
    place.country = placeObj.value(QStringLiteral("country")).toString();
    place.region = placeObj.value(QStringLiteral("region")).toString();
    place.latitude = placeObj.value(QStringLiteral("lat")).toDouble();
    place.longitude = placeObj.value(QStringLiteral("lon")).toDouble();
    place.valid = !place.name.isEmpty();

    if (!place.valid) {
        if (error)
            *error = QStringLiteral("Кэш не содержит данных о месте");
        return false;
    }

    QString parseError;
    const WeatherData parsed = WeatherData::fromApiJson(payload, place, &parseError);
    if (!parsed.valid) {
        if (error)
            *error = parseError;
        return false;
    }
    if (data)
        *data = parsed;
    if (savedAt)
        *savedAt = QDateTime::fromString(
            root.value(QStringLiteral("savedAt")).toString(), Qt::ISODate);
    return true;
}