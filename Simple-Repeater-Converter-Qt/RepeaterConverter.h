#ifndef REPEATERCONVERTER_H
#define REPEATERCONVERTER_H

#include <QMutex>
#include <QObject>
#include <QQueue>
#include <QSerialPort>
#include <QTimer>
#include <algorithm>
#include <memory>
#include <numeric>
#include <type_traits>

template <typename T>
struct ValueQueue{
    ValueQueue(int sizeQueue = 20): size(sizeQueue) {}

    T currentValue{};
    QQueue<T> statistics;
    int size;

    ValueQueue& operator=(const T& newValue){
        addValue(newValue);
        return *this;
    }

    void addValue(const T& newValue){
        while(statistics.size() >= size){
            statistics.pop_front();
        }
        statistics.push_back(newValue);

        if constexpr (std::is_same_v<T, bool>) {
            currentValue = std::any_of(
                statistics.cbegin(),
                statistics.cend(),
                [](const bool v) { return v; }
                );
        } else {
            const auto n = statistics.size();
            const T sum = std::accumulate(statistics.cbegin(), statistics.cend(), T{});
            currentValue = (n > 0) ? (sum / static_cast<T>(n)) : T{};
        }
    }
};

class RepeaterConverter : public QObject
{
    Q_OBJECT

public:
    // Values match the STM32F103 holding registers, including the baud rate index.
    enum class Interface { RS232 = 1, RS485, WiFi };
    enum class BaudRate { BR1200, BR2400, BR4800, BR9600, BR19200, BR38400, BR57600, BR115200 };
    enum class Parity { None, Even, Odd };

    struct UartConfig {
        BaudRate baudRate = BaudRate::BR115200;
        int wordLength = 8;
        Parity parity = Parity::None;
        int stopBits = 1;
    };

    struct State {
        int deviceAddress = 1;
        Interface interfaceA = Interface::RS232;
        Interface interfaceB = Interface::RS485;
        UartConfig rs232;
        UartConfig rs485;
        ValueQueue<bool> isConnected;
    };

    explicit RepeaterConverter(int numberPort, int numberAddress,
                               QObject *parent = nullptr);
    void getSafeData(State &outState) const;

public slots:
    void connectDAModule();
    void setPortAddress(int numberPort, int address);
    void setNewAddress(int address);
    void setInterfaces(RepeaterConverter::Interface a, RepeaterConverter::Interface b);
    void setRs232(const RepeaterConverter::UartConfig &config);
    void setRs485(const RepeaterConverter::UartConfig &config);
    void setSettings(const State &settings);
    void saveSettings();

private slots:
    void getDeviceData();
    void errorOccurred(QSerialPort::SerialPortError error);

private:
    template<typename T>
    QByteArray sendMessage(uint8_t function, uint16_t first, const T &value);
    void decodeSettings(const QByteArray &reply);

    bool validInterfaces(Interface a, Interface b);
    bool validUart(const UartConfig &config);
    uint16_t crc16(const QByteArray &frame);
    bool checkCRC(const QByteArray &frame);
    QByteArray word(quint16 value);
    QByteArray encodeInterfaces(Interface a, Interface b);
    QByteArray encodeUart(const UartConfig &config);
    bool validSettings(const RepeaterConverter::State &settings);

    uint8_t numberPort;
    uint8_t numberAddress;
    std::unique_ptr<QSerialPort> serialPort;
    mutable QMutex dataMutex;
    State state;
    State outState;
};

#endif // REPEATERCONVERTER_H
