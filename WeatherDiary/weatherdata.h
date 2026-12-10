#ifndef WEATHERDATA_H
#define WEATHERDATA_H

#include <QDateTime>
#include <QJsonObject>
#include <QMetaType>
#include <QString>

// Место, найденное по названию: координаты нужны для второго запроса.
struct Place {
    QString name;
    QString country;
    QString region;
    double latitude = 0.0;
    double longitude = 0.0;
    bool valid = false;

    static Place fromSearchJson(const QJsonObject& root, QString* error);
    QString display() const;
};

// Разобранный ответ о текущей погоде.
struct WeatherData {
    QString city;
    QString country;
    double latitude = 0.0;
    double longitude = 0.0;
    int weatherCode = -1;
    QString description;
    double temperature = 0.0;   // градусы Цельсия
    double feelsLike = 0.0;
    int humidity = 0;           // проценты
    double pressure = 0.0;      // гектопаскали
    double windSpeed = 0.0;     // метры в секунду
    QString timeZone;
    QDateTime observedAt;
    bool valid = false;

    static WeatherData fromApiJson(const QJsonObject& root, const Place& place,
        QString* error);
    static QString describeCode(int code);
    QJsonObject toJson() const;
    static WeatherData fromJson(const QJsonObject& object);
    QString summary() const;
};

Q_DECLARE_METATYPE(WeatherData)

#endif // WEATHERDATA_H