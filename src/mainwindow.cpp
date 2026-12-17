#include "mainwindow.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      distributionBox_(new QComboBox(this)),
      onButton_(new QPushButton(tr("Включить Linux VM"), this)),
      offButton_(new QPushButton(tr("Выключить Linux VM"), this)),
      refreshButton_(new QPushButton(tr("Обновить список"), this)),
      output_(new QPlainTextEdit(this)),
      status_(new QLabel(tr("Готово"), this)),
      process_(new QProcess(this))
{
    setWindowTitle(tr("SwitchToFreeBSD"));
    resize(620, 430);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    auto *form = new QFormLayout;
    distributionBox_->setEditable(true);
    distributionBox_->setInsertPolicy(QComboBox::NoInsert);
    form->addRow(tr("Дистрибутив:"), distributionBox_);
    layout->addLayout(form);

    auto *buttons = new QHBoxLayout;
    buttons->addWidget(onButton_);
    buttons->addWidget(offButton_);
    buttons->addWidget(refreshButton_);
    layout->addLayout(buttons);
    layout->addWidget(status_);
    output_->setReadOnly(true);
    output_->setPlaceholderText(tr("Вывод выполняемого скрипта появится здесь..."));
    layout->addWidget(output_, 1);
    setCentralWidget(central);

    connect(onButton_, &QPushButton::clicked, this, &MainWindow::switchOn);
    connect(offButton_, &QPushButton::clicked, this, &MainWindow::switchOff);
    connect(refreshButton_, &QPushButton::clicked, this, &MainWindow::refreshDistributions);
    connect(process_, &QProcess::readyReadStandardOutput, this, [this] {
        output_->appendPlainText(QString::fromLocal8Bit(process_->readAllStandardOutput()).trimmed());
    });
    connect(process_, &QProcess::readyReadStandardError, this, [this] {
        output_->appendPlainText(QString::fromLocal8Bit(process_->readAllStandardError()).trimmed());
    });
    connect(process_, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            this, &MainWindow::processFinished);
    connect(process_, &QProcess::errorOccurred, this, &MainWindow::processError);

    refreshDistributions();
}

void MainWindow::refreshDistributions()
{
    const QString selected = distributionBox_->currentText();
    distributionBox_->clear();
    QDir vmRoot(QStringLiteral("/ntfs-2TB/vm"));
    const QStringList dirs = vmRoot.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    distributionBox_->addItems(dirs);
    if (!selected.isEmpty()) {
        const int index = distributionBox_->findText(selected);
        if (index >= 0) distributionBox_->setCurrentIndex(index);
        else distributionBox_->setEditText(selected);
    }
}

QString MainWindow::findScript() const
{
    const QString besideApp = QDir(QCoreApplication::applicationDirPath())
                                  .filePath(QStringLiteral("../share/SwitchToFreeBSD/switch_vm"));
    const QString installed = QStringLiteral(SWITCH_SCRIPT_INSTALL_DIR "/switch_vm");
    const QString sourceTree = QDir(QCoreApplication::applicationDirPath())
                                   .filePath(QStringLiteral("../scripts/switch_vm"));
    for (const QString &path : {besideApp, installed, sourceTree}) {
        if (QFileInfo::exists(path) && QFileInfo(path).isFile())
            return QFileInfo(path).absoluteFilePath();
    }
    return {};
}

void MainWindow::switchOn()
{
    const QString distro = distributionBox_->currentText().trimmed();
    if (distro.isEmpty()) {
        QMessageBox::warning(this, tr("Не выбран дистрибутив"), tr("Укажите имя дистрибутива."));
        return;
    }
    if (QMessageBox::question(this, tr("Подтверждение"),
                              tr("Выполнить включение Linux VM для «%1»?\n\nСкрипт изменяет /boot/loader.conf и ссылку /bhyve/linux/linux.img.").arg(distro))
        != QMessageBox::Yes) return;
    runScript({QStringLiteral("on"), distro});
}

void MainWindow::switchOff()
{
    if (QMessageBox::question(this, tr("Подтверждение"),
                              tr("Выполнить выключение Linux VM?\nСкрипт изменит состояние linuxbox и /boot/loader.conf."))
        != QMessageBox::Yes) return;
    runScript({QStringLiteral("off")});
}

void MainWindow::runScript(const QStringList &arguments)
{
    if (process_->state() != QProcess::NotRunning) return;
    const QString script = findScript();
    if (script.isEmpty()) {
        QMessageBox::critical(this, tr("Скрипт не найден"),
                              tr("Не найден switch_vm. Установите его вместе с приложением."));
        return;
    }
    output_->clear();
    output_->appendPlainText(tr("Запуск: pkexec /bin/sh %1 %2")
                                 .arg(script, arguments.join(QLatin1Char(' '))));
    status_->setText(tr("Выполняется..."));
    setRunning(true);
    QStringList pkexecArgs{QStringLiteral("/bin/sh"), script};
    pkexecArgs.append(arguments);
    process_->start(QStringLiteral("pkexec"), pkexecArgs);
}

void MainWindow::processFinished(int exitCode, QProcess::ExitStatus status)
{
    setRunning(false);
    const bool ok = status == QProcess::NormalExit && exitCode == 0;
    status_->setText(ok ? tr("Завершено успешно") : tr("Ошибка выполнения (код %1)").arg(exitCode));
    output_->appendPlainText(ok ? tr("\nГотово.") : tr("\nКоманда завершилась с ошибкой."));
}

void MainWindow::processError(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart) {
        setRunning(false);
        status_->setText(tr("Не удалось запустить pkexec"));
        output_->appendPlainText(tr("Проверьте, что установлен polkit и доступна команда pkexec."));
    }
}

void MainWindow::setRunning(bool running)
{
    onButton_->setEnabled(!running);
    offButton_->setEnabled(!running);
    refreshButton_->setEnabled(!running);
}
