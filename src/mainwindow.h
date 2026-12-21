#pragma once

#include <QMainWindow>

class QCloseEvent;
#include <QProcess>

class QLineEdit;
class QSpinBox;
class QCheckBox;
class QComboBox;
class QPushButton;
class QPlainTextEdit;
class QLabel;

class MainWindow final : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void connectHost();
    void refreshDistributions();
    void switchOn();
    void switchOff();
    void rebootHost();
    void processFinished(int exitCode, QProcess::ExitStatus status);
    void processError(QProcess::ProcessError error);

private:
    enum class Operation { Idle, List, UploadOn, UploadOff, RunOn, RunOff, Reboot };
    QString target() const;
    QString findScript() const;
    QStringList sshOptions() const;
    QString quoteRemote(const QString &value) const;
    void startSsh(const QString &remoteCommand, Operation operation);
    void uploadScript(Operation operation);
    void runRemoteScript(Operation operation);
    void appendOutput(const QString &text);
    void setRunning(bool running);

    QLineEdit *hostEdit_;
    QLineEdit *userEdit_;
    QLineEdit *keyEdit_;
    QLineEdit *passwordEdit_;
    QComboBox *authMethodBox_;
    QSpinBox *portEdit_;
    QCheckBox *rootCheck_;
    QComboBox *distributionBox_;
    QPushButton *connectButton_;
    QPushButton *onButton_;
    QPushButton *offButton_;
    QPushButton *rebootButton_;
    QPushButton *refreshButton_;
    QPlainTextEdit *output_;
    QLabel *status_;
    QProcess *process_;
    Operation operation_ = Operation::Idle;
    QString listOutput_;
};
