#include "mainwindow.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTextCursor>
#include <QVBoxLayout>
#include <QWidget>

namespace {
const QString remoteScript = QStringLiteral("/tmp/SwitchToFreeBSD-switch_vm");
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      hostEdit_(new QLineEdit(this)),
      userEdit_(new QLineEdit(this)),
      keyEdit_(new QLineEdit(this)),
      passwordEdit_(new QLineEdit(this)),
      authMethodBox_(new QComboBox(this)),
      portEdit_(new QSpinBox(this)),
      rootCheck_(new QCheckBox(tr("Подключаюсь как root"), this)),
      distributionBox_(new QComboBox(this)),
      connectButton_(new QPushButton(tr("Подключиться / обновить"), this)),
      onButton_(new QPushButton(tr("Включить Linux VM"), this)),
      offButton_(new QPushButton(tr("Выключить Linux VM"), this)),
      rebootButton_(new QPushButton(tr("Перезагрузить FreeBSD"), this)),
      refreshButton_(new QPushButton(tr("Обновить дистрибутивы"), this)),
      output_(new QPlainTextEdit(this)),
      status_(new QLabel(tr("Не подключено"), this)),
      process_(new QProcess(this))
{
    setWindowTitle(tr("SwitchToFreeBSD — SSH control"));
    resize(720, 540);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    auto *form = new QFormLayout;

    hostEdit_->setPlaceholderText(tr("IP или имя FreeBSD-хоста"));
    userEdit_->setPlaceholderText(tr("SSH-пользователь"));
    keyEdit_->setPlaceholderText(tr("Пусто — использовать ssh-agent / стандартный ключ"));
    authMethodBox_->addItem(tr("SSH-ключ"), QStringLiteral("key"));
    authMethodBox_->addItem(tr("Пароль"), QStringLiteral("password"));
    passwordEdit_->setPlaceholderText(tr("SSH-пароль"));
    passwordEdit_->setEchoMode(QLineEdit::Password);
    portEdit_->setRange(1, 65535);
    portEdit_->setValue(22);

    auto *keyRow = new QWidget(this);
    auto *keyLayout = new QHBoxLayout(keyRow);
    keyLayout->setContentsMargins(0, 0, 0, 0);
    keyLayout->addWidget(keyEdit_, 1);
    auto *browseKey = new QPushButton(tr("Ключ..."), this);
    keyLayout->addWidget(browseKey);

    // Update both authentication inputs whenever the selected method changes.
    // Handle currentIndexChanged (programmatic changes) and activated (user selection).
    const auto updateAuthUi = [this, browseKey] {
        const bool passwordMode =
            authMethodBox_->currentData().toString() == QStringLiteral("password");
        passwordEdit_->setEnabled(passwordMode);
        keyEdit_->setEnabled(!passwordMode);
        browseKey->setEnabled(!passwordMode);
    };
    connect(authMethodBox_, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [updateAuthUi](int) { updateAuthUi(); });
    connect(authMethodBox_, qOverload<int>(&QComboBox::activated),
            this, [updateAuthUi](int) { updateAuthUi(); });
    updateAuthUi();

    form->addRow(tr("FreeBSD host:"), hostEdit_);
    form->addRow(tr("SSH user:"), userEdit_);
    form->addRow(tr("SSH port:"), portEdit_);
    form->addRow(tr("Способ авторизации:"), authMethodBox_);
    form->addRow(tr("Private key:"), keyRow);
    form->addRow(tr("SSH password:"), passwordEdit_);
    form->addRow(QString(), rootCheck_);
    layout->addLayout(form);

    auto *topButtons = new QHBoxLayout;
    topButtons->addWidget(connectButton_);
    topButtons->addWidget(refreshButton_);
    layout->addLayout(topButtons);

    auto *vmForm = new QFormLayout;
    distributionBox_->setEditable(false);
    vmForm->addRow(tr("Дистрибутив на FreeBSD:"), distributionBox_);
    layout->addLayout(vmForm);

    auto *actions = new QHBoxLayout;
    actions->addWidget(onButton_);
    actions->addWidget(offButton_);
    actions->addWidget(rebootButton_);
    layout->addLayout(actions);

    layout->addWidget(status_);
    output_->setReadOnly(true);
    output_->setPlaceholderText(tr("Здесь будет отображаться ход SSH/SCP и вывод скрипта на FreeBSD..."));
    layout->addWidget(output_, 1);
    setCentralWidget(central);

    connect(browseKey, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, tr("Выбрать SSH private key"),
                                                          QDir::homePath());
        if (!path.isEmpty()) keyEdit_->setText(path);
    });
    connect(connectButton_, &QPushButton::clicked, this, &MainWindow::connectHost);
    connect(refreshButton_, &QPushButton::clicked, this, &MainWindow::refreshDistributions);
    connect(onButton_, &QPushButton::clicked, this, &MainWindow::switchOn);
    connect(offButton_, &QPushButton::clicked, this, &MainWindow::switchOff);
    connect(rebootButton_, &QPushButton::clicked, this, &MainWindow::rebootHost);
    connect(process_, &QProcess::readyReadStandardOutput, this, [this] {
        const QString text = QString::fromLocal8Bit(process_->readAllStandardOutput());
        if (operation_ == Operation::List) listOutput_ += text;
        appendOutput(text);
    });
    connect(process_, &QProcess::readyReadStandardError, this, [this] {
        appendOutput(QString::fromLocal8Bit(process_->readAllStandardError()));
    });
    connect(process_, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            this, &MainWindow::processFinished);
    connect(process_, &QProcess::errorOccurred, this, &MainWindow::processError);

    // Restore non-secret connection settings from the previous run.
    QSettings settings(QStringLiteral("definitly486"), QStringLiteral("SwitchToFreeBSD"));
    hostEdit_->setText(settings.value(QStringLiteral("ssh/host")).toString());
    userEdit_->setText(settings.value(QStringLiteral("ssh/user")).toString());
    portEdit_->setValue(settings.value(QStringLiteral("ssh/port"), 22).toInt());
    const QString authMethod = settings.value(QStringLiteral("ssh/authMethod"), QStringLiteral("key")).toString();
    const int authIndex = authMethodBox_->findData(authMethod);
    if (authIndex >= 0) authMethodBox_->setCurrentIndex(authIndex);
    keyEdit_->setText(settings.value(QStringLiteral("ssh/privateKey")).toString());
    rootCheck_->setChecked(settings.value(QStringLiteral("ssh/root"), false).toBool());
    const QString distribution = settings.value(QStringLiteral("vm/distribution")).toString();
    if (!distribution.isEmpty()) distributionBox_->setCurrentText(distribution);

    setRunning(false);
}

QString MainWindow::target() const
{
    return userEdit_->text().trimmed() + QLatin1Char('@') + hostEdit_->text().trimmed();
}

QString MainWindow::findScript() const
{
    const QString installed = QStringLiteral(SWITCH_SCRIPT_INSTALL_DIR "/switch_vm");
    const QString besideApp = QDir(QCoreApplication::applicationDirPath())
                                  .filePath(QStringLiteral("../share/SwitchToFreeBSD/switch_vm"));
    const QString sourceTree = QDir(QCoreApplication::applicationDirPath())
                                   .filePath(QStringLiteral("../scripts/switch_vm"));
    for (const QString &path : {installed, besideApp, sourceTree}) {
        if (QFileInfo::exists(path) && QFileInfo(path).isFile())
            return QFileInfo(path).absoluteFilePath();
    }
    return {};
}

QStringList MainWindow::sshOptions() const
{
    const bool passwordMode = authMethodBox_->currentData().toString() == QStringLiteral("password");
    QStringList args{
        QStringLiteral("-p"), QString::number(portEdit_->value()),
        QStringLiteral("-o"), QString::fromLatin1(passwordMode ? "BatchMode=no" : "BatchMode=yes"),
        QStringLiteral("-o"), QStringLiteral("StrictHostKeyChecking=accept-new"),
        QStringLiteral("-o"), QStringLiteral("ConnectTimeout=10")
    };
    if (passwordMode) {
        args << QStringLiteral("-o") << QStringLiteral("PreferredAuthentications=password,keyboard-interactive")
             << QStringLiteral("-o") << QStringLiteral("PubkeyAuthentication=no");
    } else if (!keyEdit_->text().trimmed().isEmpty()) {
        args << QStringLiteral("-i") << QDir::cleanPath(keyEdit_->text().trimmed());
    }
    return args;
}

QString MainWindow::quoteRemote(const QString &value) const
{
    QString escaped = value;
    escaped.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
    return QLatin1Char('\'') + escaped + QLatin1Char('\'');
}

void MainWindow::connectHost()
{
    if (hostEdit_->text().trimmed().isEmpty() || userEdit_->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, tr("SSH"), tr("Укажите адрес FreeBSD-хоста и SSH-пользователя."));
        return;
    }
    refreshDistributions();
}

void MainWindow::refreshDistributions()
{
    if (process_->state() != QProcess::NotRunning) return;
    if (hostEdit_->text().trimmed().isEmpty() || userEdit_->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, tr("SSH"), tr("Сначала укажите FreeBSD host и SSH user."));
        return;
    }
    const QString command = QStringLiteral("for d in /ntfs-2TB/vm/*; do [ -d \"$d\" ] && basename \"$d\"; done");
    listOutput_.clear();
    output_->clear();
    startSsh(command, Operation::List);
}

void MainWindow::switchOn()
{
    const QString distro = distributionBox_->currentText().trimmed();
    if (distro.isEmpty()) {
        QMessageBox::warning(this, tr("Не выбран дистрибутив"), tr("Сначала получите список с FreeBSD-хоста."));
        return;
    }
    if (QMessageBox::question(this, tr("Подтверждение"),
                              tr("На FreeBSD-хосте выполнить switch_vm on %1?").arg(distro))
        != QMessageBox::Yes) return;
    uploadScript(Operation::UploadOn);
}

void MainWindow::switchOff()
{
    if (QMessageBox::question(this, tr("Подтверждение"),
                              tr("На FreeBSD-хосте выполнить switch_vm off?"))
        != QMessageBox::Yes) return;
    uploadScript(Operation::UploadOff);
}

void MainWindow::rebootHost()
{
    if (hostEdit_->text().trimmed().isEmpty() || userEdit_->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, tr("SSH"), tr("Укажите FreeBSD host и SSH user."));
        return;
    }
    if (QMessageBox::warning(this, tr("Перезагрузка FreeBSD"),
                             tr("Перезагрузить FreeBSD-хост %1?\n\nБудет выполнена команда doas reboot.")
                                 .arg(hostEdit_->text().trimmed()),
                             QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        != QMessageBox::Yes) return;

    output_->appendPlainText(tr("\nВыполняю на FreeBSD: doas reboot"));
    startSsh(QStringLiteral("doas reboot"), Operation::Reboot);
}

void MainWindow::uploadScript(Operation operation)
{
    if (process_->state() != QProcess::NotRunning) return;
    const QString localScript = findScript();
    if (localScript.isEmpty()) {
        QMessageBox::critical(this, tr("Скрипт не найден"),
                              tr("В комплекте приложения не найден scripts/switch_vm."));
        return;
    }
    if (hostEdit_->text().trimmed().isEmpty() || userEdit_->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, tr("SSH"), tr("Укажите FreeBSD host и SSH user."));
        return;
    }

    const bool passwordMode = authMethodBox_->currentData().toString() == QStringLiteral("password");
    if (passwordMode && passwordEdit_->text().isEmpty()) {
        QMessageBox::warning(this, tr("SSH"), tr("Введите SSH-пароль."));
        return;
    }
    operation_ = operation;
    QStringList args = sshOptions();
    args.removeAt(0); // scp uses -P, not -p
    args.prepend(QStringLiteral("-P"));
    args << localScript << (target() + QLatin1Char(':') + remoteScript);
    output_->appendPlainText(tr("\nПередача скрипта на FreeBSD: %1").arg(remoteScript));
    status_->setText(tr("Передача скрипта по SCP..."));
    setRunning(true);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    QString program = QStringLiteral("scp");
    if (passwordMode) {
        env.insert(QStringLiteral("SSHPASS"), passwordEdit_->text());
        program = QStringLiteral("sshpass");
        args.prepend(QStringLiteral("scp"));
        args.prepend(QStringLiteral("-e"));
    }
    process_->setProcessEnvironment(env);
    process_->start(program, args);
}

void MainWindow::startSsh(const QString &remoteCommand, Operation operation)
{
    const bool passwordMode = authMethodBox_->currentData().toString() == QStringLiteral("password");
    if (passwordMode && passwordEdit_->text().isEmpty()) {
        QMessageBox::warning(this, tr("SSH"), tr("Введите SSH-пароль."));
        return;
    }
    operation_ = operation;
    QStringList args = sshOptions();
    args << target() << remoteCommand;
    status_->setText(operation == Operation::List ? tr("Подключение к FreeBSD...") : tr("Выполнение на FreeBSD..."));
    setRunning(true);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    QString program = QStringLiteral("ssh");
    if (passwordMode) {
        env.insert(QStringLiteral("SSHPASS"), passwordEdit_->text());
        program = QStringLiteral("sshpass");
        args.prepend(QStringLiteral("ssh"));
        args.prepend(QStringLiteral("-e"));
    }
    process_->setProcessEnvironment(env);
    process_->start(program, args);
}

void MainWindow::runRemoteScript(Operation operation)
{
    QStringList command;
    if (!rootCheck_->isChecked())
        command << QStringLiteral("sudo") << QStringLiteral("-n");
    command << QStringLiteral("/bin/sh") << remoteScript;
    if (operation == Operation::UploadOn) {
        command << QStringLiteral("on") << quoteRemote(distributionBox_->currentText().trimmed());
        operation_ = Operation::RunOn;
    } else {
        command << QStringLiteral("off");
        operation_ = Operation::RunOff;
    }
    startSsh(command.join(QLatin1Char(' ')), operation_);
}

void MainWindow::processFinished(int exitCode, QProcess::ExitStatus status)
{
    const Operation completed = operation_;
    operation_ = Operation::Idle;
    const bool ok = status == QProcess::NormalExit && exitCode == 0;

    if (ok && (completed == Operation::UploadOn || completed == Operation::UploadOff)) {
        appendOutput(tr("Скрипт передан. Запускаю его на FreeBSD..."));
        runRemoteScript(completed);
        return;
    }

    setRunning(false);
    if (completed == Operation::List && ok) {
        const QString current = distributionBox_->currentText();
        distributionBox_->clear();
        const QStringList lines = listOutput_.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            const QString item = line.trimmed();
            if (!item.isEmpty()) distributionBox_->addItem(item);
        }
        const int index = distributionBox_->findText(current);
        if (index >= 0) distributionBox_->setCurrentIndex(index);
        status_->setText(tr("Подключено к FreeBSD"));
        appendOutput(tr("Список дистрибутивов обновлён."));
        return;
    }

    if (completed == Operation::Reboot) {
        if (ok) {
            status_->setText(tr("Команда перезагрузки отправлена"));
            appendOutput(tr("Команда doas reboot выполнена. SSH-соединение будет разорвано при перезагрузке."));
        } else {
            status_->setText(tr("SSH завершён после запроса перезагрузки"));
            appendOutput(tr("При перезагрузке SSH может оборваться до получения кода завершения. Проверьте доступность хоста через некоторое время."));
        }
        return;
    }

    status_->setText(ok ? tr("Операция завершена") : tr("Ошибка (код %1)").arg(exitCode));
    appendOutput(ok ? tr("Команда завершилась успешно.") : tr("Команда завершилась с ошибкой. Проверьте вывод выше."));
}

void MainWindow::processError(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart) {
        setRunning(false);
        operation_ = Operation::Idle;
        status_->setText(tr("Не удалось запустить ssh/scp"));
        appendOutput(tr("Проверьте установку OpenSSH client (ssh/scp). Для авторизации по паролю также требуется sshpass."));
    }
}

void MainWindow::appendOutput(const QString &text)
{
    if (!text.isEmpty()) output_->moveCursor(QTextCursor::End), output_->insertPlainText(text);
}

void MainWindow::setRunning(bool running)
{
    connectButton_->setEnabled(!running);
    refreshButton_->setEnabled(!running);
    onButton_->setEnabled(!running);
    offButton_->setEnabled(!running);
    rebootButton_->setEnabled(!running);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    // Do not persist the SSH password: QSettings is not a secure secret store.
    QSettings settings(QStringLiteral("definitly486"), QStringLiteral("SwitchToFreeBSD"));
    settings.setValue(QStringLiteral("ssh/host"), hostEdit_->text().trimmed());
    settings.setValue(QStringLiteral("ssh/user"), userEdit_->text().trimmed());
    settings.setValue(QStringLiteral("ssh/port"), portEdit_->value());
    settings.setValue(QStringLiteral("ssh/authMethod"), authMethodBox_->currentData().toString());
    settings.setValue(QStringLiteral("ssh/privateKey"), keyEdit_->text().trimmed());
    settings.setValue(QStringLiteral("ssh/root"), rootCheck_->isChecked());
    settings.setValue(QStringLiteral("vm/distribution"), distributionBox_->currentText());
    settings.sync();
    QMainWindow::closeEvent(event);
}
