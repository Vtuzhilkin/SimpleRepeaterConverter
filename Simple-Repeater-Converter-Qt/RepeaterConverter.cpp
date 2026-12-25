#include "RepeaterConverter.h"

#include <QElapsedTimer>
#include <QtEndian>
#include <type_traits>

namespace {
constexpr quint8 readHolding = 0x03;
constexpr quint8 writeSingle = 0x06;
constexpr quint8 writeMultiple = 0x10;
constexpr quint8 saveFlash = 0x41;
constexpr int registerCount = 11;
constexpr int responseTimeoutMs = 40;
}

RepeaterConverter::RepeaterConverter(int numPort, int numAddress, QObject *parent)
    : QObject(parent),
      numberPort(numPort),
      numberAddress(numAddress)
{
    state.deviceAddress = numberAddress;
    outState = state;
}

uint16_t RepeaterConverter::crc16(const QByteArray &frame)
{
    uint16_t crc = 0xffff;
    for (quint8 byte : frame) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xa001 : 0);
    }
    return crc;
}

bool RepeaterConverter::checkCRC(const QByteArray &frame)
{
    if (frame.size() < 4)
        return false;

    const int size = frame.size() - 2;
    const uint16_t crc = crc16(frame.left(size));

    return uint8_t(frame.at(size)) == (crc & 0xFF) &&
           uint8_t(frame.at(size + 1)) == (crc >> 8);
}

void RepeaterConverter::connectDAModule()
{
    if (!serialPort) {
        serialPort = std::make_unique<QSerialPort>();
        connect(serialPort.get(), &QSerialPort::errorOccurred, this, &RepeaterConverter::errorOccurred, Qt::QueuedConnection);
        QTimer::singleShot(100, this, &RepeaterConverter::getDeviceData);
    }
    serialPort->close();
    serialPort->setPortName("COM" + QString::number(numberPort));
    serialPort->setBaudRate(QSerialPort::Baud115200);
    serialPort->setDataBits(QSerialPort::Data8);
    serialPort->setParity(QSerialPort::NoParity);
    serialPort->setStopBits(QSerialPort::OneStop);
    serialPort->setFlowControl(QSerialPort::NoFlowControl);
    bool isOpen = serialPort->open(QIODevice::ReadWrite);
    int a = 0;
}

void RepeaterConverter::setPortAddress(int numPort, int address)
{
    numberPort = numPort;
    numberAddress = address;
    if(serialPort){
        serialPort->close();
    }
}

void RepeaterConverter::getDeviceData()
{
    if (!serialPort->isOpen()) {
        connectDAModule();
    }
    const QByteArray reply = sendMessage(readHolding, 0, registerCount);
    if(!reply.isEmpty()){
        decodeSettings(reply);
    }
    QMutexLocker lock(&dataMutex);
    outState = state;
    QTimer::singleShot(10, this, &RepeaterConverter::getDeviceData);
}

void RepeaterConverter::decodeSettings(const QByteArray &repsonse)
{
    if (repsonse.size() == 3 + 2 * registerCount + 2 &&
        uint8_t(repsonse.at(0)) == numberAddress &&
        uint8_t(repsonse.at(1)) == readHolding &&
        uint8_t(repsonse.at(2)) == 2 * registerCount){

        auto readRegister = [&repsonse](int index) {
            uint16_t high = uint8_t(repsonse.at(3 + 2 * index));
            uint16_t low  = uint8_t(repsonse.at(3 + 2 * index + 1));

            return uint16_t((high << 8) | low);
        };

        auto readUart = [&readRegister](int first) {
            UartConfig config;
            config.baudRate = BaudRate(readRegister(first));
            config.wordLength = readRegister(first + 1);
            config.parity = Parity(readRegister(first + 2));
            config.stopBits = readRegister(first + 3);
            return config;
        };

        state.deviceAddress = readRegister(0);
        state.interfaceA = Interface(readRegister(1));
        state.interfaceB = Interface(readRegister(2));
        state.rs232 = readUart(3);
        state.rs485 = readUart(7);
    }
}

void RepeaterConverter::errorOccurred(QSerialPort::SerialPortError error)
{
    if (error == QSerialPort::ResourceError || error == QSerialPort::PermissionError ||
        error == QSerialPort::DeviceNotFoundError) {
        if(serialPort){
            serialPort->close();
        }
    }
}

void RepeaterConverter::getSafeData(State &outDataState) const
{
    QMutexLocker lock(&dataMutex);
    outDataState = outState;
}

template<typename T>
QByteArray RepeaterConverter::sendMessage(uint8_t function, uint16_t firstRegister, const T& valueRegist)
{
    QByteArray response;
    bool connected = false;
    if(serialPort && serialPort->isOpen()){
        QByteArray request;
        request.append(numberAddress);
        request.append(function);
        request += word(firstRegister);

        if constexpr (std::is_same_v<std::decay_t<T>, QByteArray>) {
            request += word(valueRegist.size()/2);
            request.append(char(valueRegist.size()));
            request += valueRegist;
        }else{
            request += word(valueRegist);
        }

        uint16_t crc = crc16(request);
        request.append(char(crc));
        request.append(char(crc >> 8));
        serialPort->flush();
        serialPort->clear();
        serialPort->write(request);
        serialPort->waitForBytesWritten(responseTimeoutMs);
        if (serialPort->waitForReadyRead(responseTimeoutMs)){
            while(serialPort->bytesAvailable() || serialPort->waitForReadyRead(20)) {
                response += serialPort->read(serialPort->bytesAvailable());
            }
            if(checkCRC(response)){
                connected = true;
            }else{
                response.clear();
            }
        }
    }
    state.isConnected = connected;
    return response;
}

QByteArray RepeaterConverter::word(uint16_t value)
{
    QByteArray data;
    data.append((value >> 8) & 0xFF);
    data.append(value & 0xFF);
    return data;
}

QByteArray RepeaterConverter::encodeInterfaces(Interface a, Interface b)
{
    return word(uint16_t(a)) + word(uint16_t(b));
}

QByteArray RepeaterConverter::encodeUart(const UartConfig &config)
{
    return word(quint16(config.baudRate)) + word(config.wordLength) +
           word(quint16(config.parity)) + word(config.stopBits);
}

bool RepeaterConverter::validInterfaces(Interface a, Interface b)
{
    return a >= Interface::RS232 && a <= Interface::WiFi &&
           b >= Interface::RS232 && b <= Interface::WiFi && a != b;
}

bool RepeaterConverter::validUart(const UartConfig &config)
{
    return config.baudRate >= BaudRate::BR1200 && config.baudRate <= BaudRate::BR115200 &&
           (config.wordLength == 8 || config.wordLength == 9) &&
           config.parity >= Parity::None && config.parity <= Parity::Odd &&
           (config.stopBits == 1 || config.stopBits == 2);
}

bool RepeaterConverter::validSettings(const State &settings)
{
    return settings.deviceAddress >= 1 && settings.deviceAddress <= 247 &&
           validInterfaces(settings.interfaceA, settings.interfaceB) &&
           validUart(settings.rs232) && validUart(settings.rs485);
}

void RepeaterConverter::setNewAddress(int address)
{
    if(!sendMessage(0x06, 0x00, address).isEmpty()){
        numberAddress = address;
    }
}

void RepeaterConverter::setInterfaces(Interface a, Interface b)
{
    if (validInterfaces(a, b)){
        sendMessage(writeMultiple, 0x0001, encodeInterfaces(a, b));
    }
}

void RepeaterConverter::setRs232(const UartConfig &config)
{
    if (validUart(config)){
        sendMessage(writeMultiple, 0x0003, encodeUart(config));
    }
}

void RepeaterConverter::setRs485(const UartConfig &config)
{
    if (validUart(config)){
        sendMessage(writeMultiple, 0x0007, encodeUart(config));
    }
}

void RepeaterConverter::setSettings(const State &settings)
{
    if (validSettings(settings)){
        const QByteArray data = word(settings.deviceAddress) +
                                encodeInterfaces(settings.interfaceA, settings.interfaceB) +
                                encodeUart(settings.rs232) + encodeUart(settings.rs485);
        if(!sendMessage(writeMultiple, 0x0000, data).isEmpty()){
            numberAddress = settings.deviceAddress;
        }
    }
}

void RepeaterConverter::saveSettings()
{
    sendMessage(saveFlash, 0, 0);
}
