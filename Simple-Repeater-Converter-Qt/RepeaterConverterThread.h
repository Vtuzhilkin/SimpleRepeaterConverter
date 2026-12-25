#ifndef REPEATERCONVERTERTHREAD_H
#define REPEATERCONVERTERTHREAD_H

#include "RepeaterConverter.h"
#include <QThread>

class RepeaterConverterThread : public QObject
{
    Q_OBJECT

public:
    explicit RepeaterConverterThread(QObject *parent = nullptr);
    ~RepeaterConverterThread() override;

    void getSafeData(RepeaterConverter::State &outState) const;

signals:
    void setPortAddress(int numberPort, int address);
    void setNewAddress(int address);
    void setInterfaces(RepeaterConverter::Interface a, RepeaterConverter::Interface b);
    void setRs232(const RepeaterConverter::UartConfig &config);
    void setRs485(const RepeaterConverter::UartConfig &config);
    void setSettings(const RepeaterConverter::State &settings);
    void saveSettings();

private:
    QThread repeaterConverterThread;
    RepeaterConverter *repeaterConverter;
};

#endif // REPEATERCONVERTERTHREAD_H
