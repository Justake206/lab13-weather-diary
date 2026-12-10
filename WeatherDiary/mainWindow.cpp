#include "mainwindow.h"
#include "weatherclient.h"

#include <QDebug>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QLocale>

MainWindow::MainWindow(QWidget* parent)
    : QWidget(parent)
{
    m_client = new WeatherClient(this);
    setupUi();

    connect(m_client, &WeatherClient::weatherReceived, this, &MainWindow::onWeatherReceived);
    connect(m_client, &WeatherClient::requestFailed, this, &MainWindow::onRequestFailed);
    connect(m_client, &WeatherClient::stageChanged, this, &MainWindow::onStageChanged);
    connect(m_client, &WeatherClient::logLine, this, &MainWindow::onLogLine);

    log(QStringLiteral("[INIT] каталог кэша: %1").arg(WeatherClient::cacheDirectory()));
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("WeatherDiary — погода (HTTP + JSON)"));
    resize(880, 640);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(8);

    // Верхняя панель.
    auto* top = new QHBoxLayout();
    m_cityEdit = new QLineEdit(this);
    m_cityEdit->setPlaceholderText(QStringLiteral("Город (например, Москва)"));
    m_searchBtn = new QPushButton(QStringLiteral("Узнать погоду"), this);
    m_cacheBtn = new QPushButton(QStringLiteral("Из кэша"), this);
    m_diaryBtn = new QPushButton(QStringLiteral("В дневник"), this);
    top->addWidget(new QLabel(QStringLiteral("Город:"), this));
    top->addWidget(m_cityEdit, 1);
    top->addWidget(m_searchBtn);
    top->addWidget(m_cacheBtn);
    top->addWidget(m_diaryBtn);
    root->addLayout(top);

    // Карточка.
    m_card = new QLabel(QStringLiteral("Данных пока нет"), this);
    m_card->setWordWrap(true);
    m_card->setStyleSheet(QStringLiteral(
        "QLabel { background: #f4f6f8; border: 1px solid #c9d1d9; "
        "border-radius: 8px; padding: 12px; font-size: 14px; }"));
    root->addWidget(m_card);

    // Дневник.
    auto* diaryRow = new QHBoxLayout();
    m_diary = new QListWidget(this);
    diaryRow->addWidget(m_diary, 1);
    root->addLayout(diaryRow, 1);

    // Статус + лог.
    m_status = new QLabel(QStringLiteral("Готово"), this);
    root->addWidget(m_status);

    m_log = new QPlainTextEdit(this);
    m_log->setReadOnly(true);
    m_log->setMaximumHeight(160);
    root->addWidget(m_log);

    connect(m_searchBtn, &QPushButton::clicked, this, &MainWindow::onRequestWeather);
    connect(m_cityEdit, &QLineEdit::returnPressed, this, &MainWindow::onRequestWeather);
    connect(m_cacheBtn, &QPushButton::clicked, this, [this]() {
        QString error;
        WeatherData data;
        QDateTime savedAt;
        if (!m_client->loadFromCache(m_cityEdit->text().trimmed(), &data, &error, &savedAt)) {
            log(QStringLiteral("[CACHE-ERROR] %1").arg(error));
            return;
        }
        updateCard(data, true);
        if (savedAt.isValid())
            log(QStringLiteral("[CACHE] возраст: %1 мин")
                .arg(savedAt.secsTo(QDateTime::currentDateTime()) / 60));
        });
    connect(m_diaryBtn, &QPushButton::clicked, this, &MainWindow::onDiaryAdd);
}

void MainWindow::onRequestWeather()
{
    const QString city = m_cityEdit->text().trimmed();
    if (city.isEmpty()) return;
    m_status->setText(QStringLiteral("Запрос..."));
    m_client->requestWeather(city);
}

void MainWindow::onWeatherReceived(const WeatherData& data, bool fromCache)
{
    m_current = data;
    updateCard(data, fromCache);
    m_status->setText(QStringLiteral("%1: обновлено").arg(data.city));
}

void MainWindow::onRequestFailed(const QString& message)
{
    m_status->setText(QStringLiteral("Ошибка: %1").arg(message));
    log(QStringLiteral("[FAIL] %1").arg(message));
}

void MainWindow::onStageChanged(const QString& stage)
{
    m_status->setText(stage);
}

void MainWindow::onLogLine(const QString& line)
{
    log(line);
}

void MainWindow::onDiaryAdd()
{
    if (!m_current.valid) {
        m_status->setText(QStringLiteral("Нечего записывать — сначала получите погоду"));
        return;
    }
    const QString line = QStringLiteral("%1 | %2")
        .arg(QDateTime::currentDateTime().toString(Qt::ISODate),
            m_current.summary());
    m_diary->addItem(line);
    log(QStringLiteral("[DIARY] %1").arg(line));
}

void MainWindow::updateCard(const WeatherData& data, bool fromCache)
{
    const QString src = fromCache ? QStringLiteral("КЭШ") : QStringLiteral("СЕТЬ");
    m_card->setText(
        QStringLiteral(
            "<b>%1</b> (%2)<br>"
            "<span style='font-size:24px;'>%3 °C</span> — %4<br>"
            "Ощущается как: %5 °C<br>"
            "Влажность: %6%<br>"
            "Давление: %7 гПа<br>"
            "Ветер: %8 м/с<br>"
            "Наблюдение: %9 (%10)"
        ).arg(data.city, data.country)
        .arg(QLocale().toString(data.temperature, 'f', 1))
        .arg(data.description)
        .arg(QLocale().toString(data.feelsLike, 'f', 1))
        .arg(data.humidity)
        .arg(QLocale().toString(data.pressure, 'f', 0))
        .arg(QLocale().toString(data.windSpeed, 'f', 1))
        .arg(data.observedAt.toString(Qt::ISODate))
        .arg(src));
}

void MainWindow::log(const QString& line)
{
    m_log->appendPlainText(line);
    qDebug().noquote() << line;
}