#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* CubeMX startup and main loop entry points. */
void RepeaterConverter_Init(void);
void RepeaterConverter_Process(void);

#ifdef __cplusplus
}

#include "stm32f1xx_hal.h"

class RepeaterConverter
{
public:
    constexpr RepeaterConverter(UART_HandleTypeDef &uart1, UART_HandleTypeDef &uart2,
                                UART_HandleTypeDef &uart3)
        : huart1(&uart1), huart2(&uart2), huart3(&uart3) {}

    enum class Interface : uint8_t { RS232 = 1, RS485 = 2, WiFi = 3 };
    enum class BaudRate : uint8_t
    {
        BR1200 = 0, BR2400, BR4800, BR9600, BR19200, BR38400, BR57600, BR115200
    };
    enum class Parity : uint8_t { None = 0, Even = 1, Odd = 2 };

    struct UartConfig
    {
        BaudRate baudRate;
        uint8_t wordLength;
        Parity parity;
        uint8_t stopBits;
    };

    static constexpr bool checkInterfaces(Interface a, Interface b)
    {
        return a >= Interface::RS232 && a <= Interface::WiFi &&
               b >= Interface::RS232 && b <= Interface::WiFi && a != b;
    }

    void init();
    void process();
    bool saveSettings();

private:
    // main.c owns the handles and initializes them through CubeMX.
    UART_HandleTypeDef *const huart1; // RS-232, PA9/PA10
    UART_HandleTypeDef *const huart2; // ESP-01, PA2/PA3
    UART_HandleTypeDef *const huart3; // RS-485, PB10/PB11

    struct Settings
    {
        uint8_t deviceAddress = 1;
        Interface interfaceA = Interface::RS232;
        Interface interfaceB = Interface::RS485;
        UartConfig rs232 = {BaudRate::BR115200, 8, Parity::None, 1};
        UartConfig rs485 = {BaudRate::BR115200, 8, Parity::None, 1};
    };

    Settings settings;
    uint32_t lastRecordAddress = 0;
    uint32_t settingsSequence = 0;

    static constexpr uint16_t registerCount = 11;
    static constexpr uint8_t saveFunction = 0x41;
    static constexpr uint16_t maxFrameSize = 256;
    static constexpr uint32_t fragmentTimeoutMs = 100;

    // One partial RTU frame plus the next full-speed USB packet.
    uint8_t rx[maxFrameSize + 64] = {};
    uint16_t rxSize = 0;
    uint32_t lastRxTick = 0;
    uint8_t response[5 + 2 * registerCount] = {};
    uint16_t responseSize = 0;

    static uint16_t calculateCRC(const uint8_t *data, uint16_t size);
    static bool checkCRC(const uint8_t *data, uint16_t size);
    void loadSettings();
    uint8_t applyUartSettings(const Settings &next);
    void receiveUSB();
    static uint16_t readRegister(const Settings &source, uint16_t address);
    static bool validateRegister(uint16_t address, uint16_t value);
    static void writeRegister(Settings &target, uint16_t address, uint8_t data);
    void readHoldingRegisters(const uint8_t *request);
    void writeRegisters(const uint8_t *request);
    void exception(uint8_t function, uint8_t code);
    void sendResponse();
};
#endif
