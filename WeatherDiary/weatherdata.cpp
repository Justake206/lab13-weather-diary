#include "weatherdata.h"
#include <QJsonArray>
#include <QJsonValue>
#include <QLocale>

Place Place::fromSearchJson(const QJsonObject& root, QString* error)
{
    const auto fail = [error](const QString& text) {
        if (error) *error = text;
        return Place();
        };

    if (root.isEmpty())
        return fail(QStringLiteral("Пустой ответ справочника мест"));

    if (!root.contains(QStringLiteral("results")))
        return fail(QStringLiteral("Город не найден: совпадений нет"));

    const QJsonArray results = root.value(QStringLiteral("results")).toArray();
    if (results.isEmpty())
        return fail(QStringLiteral("Город не найден: список совпадений пуст"));

    const QJsonObject first = results.at(0).toObject();
    if (!first.contains(QStringLiteral("latitude")) || !first.contains(QStringLiteral("longitude")))
        return fail(QStringLiteral("В результате поиска нет координат"));

    Place place;
    place.name = first.value(QStringLiteral("name")).toString();
    place.country = first.value(QStringLiteral("country")).toString();
    place.region = first.value(QStringLiteral("admin1")).toString();
    place.latitude = first.value(QStringLiteral("latitude")).toDouble();
    place.longitude = first.value(QStringLiteral("longitude")).toDouble();
    place.valid = true;

    if (error) error->clear();
    return place;
}

QString Place::display() const
{
    if (region.isEmpty())
        return QStringLiteral("%1, %2").arg(name, country);
    return QStringLiteral("%1 (%2), %3").arg(name, region, country);
}

QString WeatherData::describeCode(int code)
{
    switch (code) {
    case 0:  return QStringLiteral("Ясно");
    case 1:  return QStringLiteral("Преимущественно ясно");
    case 2:  return QStringLiteral("Переменная облачность");
    case 3:  return QStringLiteral("Пасмурно");
    case 45: return QStringLiteral("Туман");
    case 48: return QStringLiteral("Изморозь от тумана");
    case 51: return QStringLiteral("Слабая морось");
    case 53: return QStringLiteral("Морось");
    case 55: return QStringLiteral("Сильная морось");
    case 56: case 57: return QStringLiteral("Ледяная морось");
    case 61: return QStringLiteral("Слабый дождь");
    case 63: return QStringLiteral("Дождь");
    case 65: return QStringLiteral("Сильный дождь");
    case 66: case 67: return QStringLiteral("Ледяной дождь");
    case 71: return QStringLiteral("Слабый снег");
    case 73: return QStringLiteral("Снег");
    case 75: return QStringLiteral("Сильный снег");
    case 77: return QStringLiteral("Снежные зёрна");
    case 80: return QStringLiteral("Слабый ливень");
    case 81: return QStringLiteral("Ливень");
    case 82: return QStringLiteral("Сильный ливень");
    case 85: case 86: return QStringLiteral("Снежный ливень");
    case 95: return QStringLiteral("Гроза");
    case 96: case 99: return QStringLiteral("Гроза с градом");
    default: return QStringLiteral("Код погоды %1 (описание неизвестно)").arg(code);
    }
}

WeatherData WeatherData::fromApiJson(const QJsonObject& root, const Place& place, QString* error)
{
    const auto fail = [error](const QString& text) {
        if (error) *error = text;
        return WeatherData();
        };

    if (root.isEmpty())
        return fail(QStringLiteral("Пустой ответ о погоде"));

    if (root.value(QStringLiteral("error")).toBool())
        return fail(QStringLiteral("Сервис вернул ошибку: %1")
            .arg(root.value(QStringLiteral("reason")).toString()));

    const QJsonObject current = root.value(QStringLiteral("current")).toObject();
    if (current.isEmpty())
        return fail(QStringLiteral("В ответе нет объекта current с текущей погодой"));

    if (!current.contains(QStringLiteral("temperature_2m"))
        || !current.contains(QStringLiteral("relative_humidity_2m")))
        return fail(QStringLiteral("В текущей погоде нет температуры или влажности"));

    WeatherData data;
    data.city = place.name;
    data.country = place.country;
    data.latitude = place.latitude;
    data.longitude = place.longitude;
    data.temperature = current.value(QStringLiteral("temperature_2m")).toDouble();
    data.feelsLike = current.value(QStringLiteral("apparent_temperature")).toDouble(data.temperature);
    data.humidity = current.value(QStringLiteral("relative_humidity_2m")).toInt();
    data.pressure = current.value(QStringLiteral("pressure_msl")).toDouble();
    data.windSpeed = current.value(QStringLiteral("wind_speed_10m")).toDouble();
    data.weatherCode = current.value(QStringLiteral("weather_code")).toInt(-1);
    data.description = describeCode(data.weatherCode);
    data.timeZone = root.value(QStringLiteral("timezone")).toString();
    data.observedAt = QDateTime::fromString(current.value(QStringLiteral("time")).toString(), Qt::ISODate);
    if (!data.observedAt.isValid())
        data.observedAt = QDateTime::currentDateTime();
    data.valid = true;

    if (error) error->clear();
    return data;
}

QJsonObject WeatherData::toJson() const
{
    QJsonObject object;
    object[QStringLiteral("city")] = city;
    object[QStringLiteral("country")] = country;
    object[QStringLiteral("latitude")] = latitude;
    object[QStringLiteral("longitude")] = longitude;
    object[QStringLiteral("weatherCode")] = weatherCode;
    object[QStringLiteral("description")] = description;
    object[QStringLiteral("temperature")] = temperature;
    object[QStringLiteral("feelsLike")] = feelsLike;
    object[QStringLiteral("humidity")] = humidity;
    object[QStringLiteral("pressure")] = pressure;
    object[QStringLiteral("windSpeed")] = windSpeed;
    object[QStringLiteral("timeZone")] = timeZone;
    object[QStringLiteral("observedAt")] = observedAt.toString(Qt::ISODate);
    return object;
}

WeatherData WeatherData::fromJson(const QJsonObject& object)
{
    WeatherData data;
    data.city = object.value(QStringLiteral("city")).toString();
    data.country = object.value(QStringLiteral("country")).toString();
    data.latitude = object.value(QStringLiteral("latitude")).toDouble();
    data.longitude = object.value(QStringLiteral("longitude")).toDouble();
    data.weatherCode = object.value(QStringLiteral("weatherCode")).toInt(-1);
    data.description = object.value(QStringLiteral("description")).toString();
    data.temperature = object.value(QStringLiteral("temperature")).toDouble();
    data.feelsLike = object.value(QStringLiteral("feelsLike")).toDouble();
    data.humidity = object.value(QStringLiteral("humidity")).toInt();
    data.pressure = object.value(QStringLiteral("pressure")).toDouble();
    data.windSpeed = object.value(QStringLiteral("windSpeed")).toDouble();
    data.timeZone = object.value(QStringLiteral("timeZone")).toString();
    data.observedAt = QDateTime::fromString(object.value(QStringLiteral("observedAt")).toString(), Qt::ISODate);
    data.valid = object.contains(QStringLiteral("city")) && object.contains(QStringLiteral("temperature"));
    return data;
}

QString WeatherData::summary() const
{
    return QStringLiteral("%1: %2 °C, влажность %3%, %4")
        .arg(city, QLocale().toString(temperature, 'f', 1))
        .arg(humidity)
        .arg(description);
}