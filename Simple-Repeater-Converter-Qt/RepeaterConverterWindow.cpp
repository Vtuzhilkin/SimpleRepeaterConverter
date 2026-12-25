#include "RepeaterConverterWindow.h"
#include "./ui_repeaterconverterwindow.h"

#include <QCoreApplication>
#include <QSettings>
#include <QSignalBlocker>

RepeaterConverterWindow::RepeaterConverterWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::RepeaterConverterWindow),
    iniFile(QCoreApplication::applicationDirPath() + "/" + QCoreApplication::applicationName() + ".ini", QSettings::IniFormat)
{
    ui->setupUi(this);
    numberPort = iniFile.value("RepeaterConverter/Port", 7).toInt();
    numberAddress = iniFile.value("RepeaterConverter/Address", 1).toInt();

    ui->lineEdit_COMPort->setText(QString::number(numberPort));
    ui->lineEdit_Address->setText(QString::number(numberAddress));

    connect(&updateTimer, &QTimer::timeout, this, &RepeaterConverterWindow::updateWindow);
    updateTimer.start(1000);

    ui->lineEdit_COMPort->installEventFilter(this);
    ui->lineEdit_Address->installEventFilter(this);
}

RepeaterConverterWindow::~RepeaterConverterWindow()
{
    delete ui;
}

bool RepeaterConverterWindow::eventFilter(QObject* object, QEvent* event){
    if (event->type() == QEvent::MouseButtonRelease && dynamic_cast<QLineEdit*>(object) != nullptr
        && (dynamic_cast<QLineEdit*>(object))->isEnabled()) {
        std::unique_ptr<NumkeyBoardDialog> numkeyBoardDialog(new NumkeyBoardDialog());
        numkeyBoardDialog->exec();
        if (!numkeyBoardDialog->getNumber().isEmpty()) {
            (dynamic_cast<QLineEdit*>(object))->setText(numkeyBoardDialog->getNumber());
        }
    }
    return false;
}

void RepeaterConverterWindow::updateWindow()
{
    repeaterConverterThread.getSafeData(state);
    ui->comboBox_InterfaceA->setCurrentIndex(int(state.interfaceA) - 1);
    ui->comboBox_InterfaceB->setCurrentIndex(int(state.interfaceB) - 1);
    ui->comboBox_RS232_BaudeRate->setCurrentIndex(int(state.rs232.baudRate));
    ui->comboBox_RS232_WordLength->setCurrentIndex(state.rs232.wordLength - 8);
    ui->comboBox_RS232_Parity->setCurrentIndex(int(state.rs232.parity));
    ui->comboBox_RS232_StopBits->setCurrentIndex(state.rs232.stopBits - 1);
    ui->comboBox_RS485_BaudeRate->setCurrentIndex(int(state.rs485.baudRate));
    ui->comboBox_RS485_WordLength->setCurrentIndex(state.rs485.wordLength - 8);
    ui->comboBox_RS485_Parity->setCurrentIndex(int(state.rs485.parity));
    ui->comboBox_RS485_StopBits->setCurrentIndex(state.rs485.stopBits - 1);

    ui->label_Interface_A->setEnabled(state.isConnected.currentValue);
    ui->label_Interface_B->setEnabled(state.isConnected.currentValue);
    ui->comboBox_InterfaceA->setEnabled(state.isConnected.currentValue);
    ui->comboBox_InterfaceB->setEnabled(state.isConnected.currentValue);
    ui->groupBox_RS232->setEnabled(state.isConnected.currentValue);
    ui->groupBox_RS485->setEnabled(state.isConnected.currentValue);
}

void RepeaterConverterWindow::on_comboBox_InterfaceA_currentIndexChanged(int index)
{
    repeaterConverterThread.setInterfaces(RepeaterConverter::Interface(ui->comboBox_InterfaceA->currentIndex() + 1),
                                          RepeaterConverter::Interface(ui->comboBox_InterfaceB->currentIndex() + 1));
}

void RepeaterConverterWindow::on_comboBox_InterfaceB_currentIndexChanged(int index)
{
    repeaterConverterThread.setInterfaces(RepeaterConverter::Interface(ui->comboBox_InterfaceA->currentIndex() + 1),
                                          RepeaterConverter::Interface(ui->comboBox_InterfaceB->currentIndex() + 1));
}


void RepeaterConverterWindow::on_comboBox_RS232_BaudeRate_currentIndexChanged(int index)
{
    state.rs232.baudRate = RepeaterConverter::BaudRate(index);
    repeaterConverterThread.setRs232(state.rs232);
}

void RepeaterConverterWindow::on_comboBox_RS232_WordLength_currentIndexChanged(int index)
{
    state.rs232.wordLength = index + 8;
    repeaterConverterThread.setRs232(state.rs232);
}

void RepeaterConverterWindow::on_comboBox_RS232_Parity_currentIndexChanged(int index)
{
    state.rs232.parity = RepeaterConverter::Parity(index);
    repeaterConverterThread.setRs232(state.rs232);
}

void RepeaterConverterWindow::on_comboBox_RS232_StopBits_currentIndexChanged(int index)
{
    state.rs232.stopBits = index + 1;
    repeaterConverterThread.setRs232(state.rs232);
}

void RepeaterConverterWindow::on_comboBox_RS485_BaudeRate_currentIndexChanged(int index)
{
    state.rs485.baudRate = RepeaterConverter::BaudRate(index);
    repeaterConverterThread.setRs485(state.rs485);
}

void RepeaterConverterWindow::on_comboBox_RS485_WordLength_currentIndexChanged(int index)
{
    state.rs485.wordLength = index + 8;
    repeaterConverterThread.setRs485(state.rs485);
}

void RepeaterConverterWindow::on_comboBox_RS485_Parity_currentIndexChanged(int index)
{
    state.rs485.parity = RepeaterConverter::Parity(index);
    repeaterConverterThread.setRs485(state.rs485);
}

void RepeaterConverterWindow::on_comboBox_RS485_StopBits_currentIndexChanged(int index)
{
    state.rs485.stopBits = index + 1;
    repeaterConverterThread.setRs485(state.rs485);
}


void RepeaterConverterWindow::on_lineEdit_Address_textChanged(const QString &text)
{
    repeaterConverterThread.setPortAddress(ui->lineEdit_COMPort->text().toInt(), ui->lineEdit_Address->text().toInt());
    iniFile.setValue("RepeaterConverter/Address", text);
}

void RepeaterConverterWindow::on_lineEdit_COMPort_textChanged(const QString &text)
{
    repeaterConverterThread.setPortAddress(ui->lineEdit_COMPort->text().toInt(), ui->lineEdit_Address->text().toInt());
    iniFile.setValue("RepeaterConverter/Port", text);
}


void RepeaterConverterWindow::on_pushButton_Save_clicked()
{
    repeaterConverterThread.saveSettings();
}

