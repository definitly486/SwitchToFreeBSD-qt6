#pragma once

#include <QMainWindow>
#include <QProcess>

class QComboBox;
class QPushButton;
class QPlainTextEdit;
class QLabel;

class MainWindow final : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    void refreshDistributions();
    void switchOn();
    void switchOff();
    void processFinished(int exitCode, QProcess::ExitStatus status);
    void processError(QProcess::ProcessError error);

private:
    void runScript(const QStringList &arguments);
    QString findScript() const;
    void setRunning(bool running);

    QComboBox *distributionBox_;
    QPushButton *onButton_;
    QPushButton *offButton_;
    QPushButton *refreshButton_;
    QPlainTextEdit *output_;
    QLabel *status_;
    QProcess *process_;
};
