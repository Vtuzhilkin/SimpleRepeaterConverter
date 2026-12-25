#ifndef REPEATERCONVERTERWINDOW_H
#define REPEATERCONVERTERWINDOW_H

#include <QMainWindow>
#include <QTimer>
#include "RepeaterConverterThread.h"
#include "NumkeyBoardDialog.h"
#include "QSettingsEx.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class RepeaterConverterWindow;
}
QT_END_NAMESPACE

class RepeaterConverterWindow : public QMainWindow
{
    Q_OBJECT

public:
    RepeaterConverterWindow(QWidget *parent = nullptr);
    ~RepeaterConverterWindow();

protected slots:
    bool eventFilter(QObject *object, QEvent *event) override;
private slots:
    void on_comboBox_InterfaceA_currentIndexChanged(int index);
    void on_comboBox_InterfaceB_currentIndexChanged(int index);
    void on_comboBox_RS232_BaudeRate_currentIndexChanged(int index);
    void on_comboBox_RS232_WordLength_currentIndexChanged(int index);
    void on_comboBox_RS232_Parity_currentIndexChanged(int index);
    void on_comboBox_RS232_StopBits_currentIndexChanged(int index);
    void on_comboBox_RS485_BaudeRate_currentIndexChanged(int index);
    void on_comboBox_RS485_WordLength_currentIndexChanged(int index);
    void on_comboBox_RS485_Parity_currentIndexChanged(int index);
    void on_comboBox_RS485_StopBits_currentIndexChanged(int index);
    void on_lineEdit_Address_textChanged(const QString &text);
    void on_lineEdit_COMPort_textChanged(const QString &text);

    void updateWindow();
    void on_pushButton_Save_clicked();

private:

    Ui::RepeaterConverterWindow *ui;
    RepeaterConverterThread repeaterConverterThread;
    RepeaterConverter::State state;
    QSettingsEx iniFile;
    QTimer updateTimer;
    int numberPort = 0;
    int numberAddress = 0;
};
#endif // REPEATERCONVERTERWINDOW_H
