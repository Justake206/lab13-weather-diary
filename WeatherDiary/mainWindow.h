#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QWidget>
#include "weatherdata.h"

class QLineEdit;
class QPushButton;
class QLabel;
class QPlainTextEdit;
class QListWidget;
class WeatherClient;

class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void onRequestWeather();
    void onWeatherReceived(const WeatherData& data, bool fromCache);
    void onRequestFailed(const QString& message);
    void onStageChanged(const QString& stage);
    void onLogLine(const QString& line);
    void onDiaryAdd();

private:
    void setupUi();
    void updateCard(const WeatherData& data, bool fromCache);
    void log(const QString& line); // <--- ВОТ ЭТА СТРОКА

    WeatherClient* m_client = nullptr;
    QLineEdit* m_cityEdit = nullptr;
    QPushButton* m_searchBtn = nullptr;
    QPushButton* m_cacheBtn = nullptr;
    QPushButton* m_diaryBtn = nullptr;
    QLabel* m_status = nullptr;
    QLabel* m_card = nullptr;
    QListWidget* m_diary = nullptr;
    QPlainTextEdit* m_log = nullptr; // <--- И ВОТ ЭТА СТРОКА

    WeatherData m_current;
};

#endif // MAINWINDOW_H