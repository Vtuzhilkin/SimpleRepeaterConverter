#include "RepeaterConverter.h"
#include "main.h"
#include "usbd_cdc_if.h"
#include <string.h>

extern "C"
{
extern UART_HandleTypeDef huart1;
extern UART_HandleTypeDef huart2;
extern UART_HandleTypeDef huart3;
}

namespace
{
RepeaterConverter converter(huart1, huart2, huart3);

uint16_t readBE(const uint8_t *p)
{
    return static_cast<uint16_t>((p[0] << 8) | p[1]);
}

// Only validated register values reach this function, including after a Flash load.
UART_InitTypeDef uartInit(UART_InitTypeDef init, const RepeaterConverter::UartConfig &config)
{
    static constexpr uint32_t rates[] = {1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200};
    static constexpr uint32_t parity[] = {UART_PARITY_NONE, UART_PARITY_EVEN, UART_PARITY_ODD};

    init.BaudRate = rates[static_cast<uint8_t>(config.baudRate)];
    // STM32 word length includes the parity bit when parity is enabled.
    init.WordLength = config.wordLength == 9 ? UART_WORDLENGTH_9B : UART_WORDLENGTH_8B;
    init.Parity = parity[static_cast<uint8_t>(config.parity)];
    init.StopBits = config.stopBits == 2 ? UART_STOPBITS_2 : UART_STOPBITS_1;
    return init;
}
}

extern "C" void RepeaterConverter_Init(void)
{
    converter.init();
}

extern "C" void RepeaterConverter_Process(void)
{
    converter.process();
}

void RepeaterConverter::init()
{
    loadSettings();
    if (applyUartSettings(settings) != 0)
    {
        Error_Handler();
    }
}

// Return zero on success or a Modbus exception code.
uint8_t RepeaterConverter::applyUartSettings(const Settings &next)
{
    struct Update
    {
        UART_HandleTypeDef *port;
        UART_InitTypeDef before;
        UART_InitTypeDef after;

        bool changed() const
        {
            return before.BaudRate != after.BaudRate || before.WordLength != after.WordLength ||
                   before.Parity != after.Parity || before.StopBits != after.StopBits;
        }
    };

    const Update updates[] = {
        {huart1, huart1->Init, uartInit(huart1->Init, next.rs232)},
        {huart3, huart3->Init, uartInit(huart3->Init, next.rs485)}
    };

    // Check both ports before touching either one. Never interrupt an active transfer.
    for (const Update &update : updates)
    {
        if (update.changed() && HAL_UART_GetState(update.port) != HAL_UART_STATE_READY)
        {
            return 0x06; // Device busy
        }
    }

    for (const Update &update : updates)
    {
        if (!update.changed())
        {
            continue;
        }
        update.port->Init = update.after;
        if (HAL_UART_Init(update.port) != HAL_OK)
        {
            // Restore the failed port and any earlier port changed by this request.
            for (const Update &restore : updates)
            {
                if (restore.changed())
                {
                    restore.port->Init = restore.before;
                    (void)HAL_UART_Init(restore.port);
                }
                if (&restore == &update)
                {
                    break;
                }
            }
            return 0x04; // Device failure
        }
    }
    return 0;
}

uint16_t RepeaterConverter::calculateCRC(const uint8_t *data, uint16_t size)
{
    uint16_t crc = 0xFFFF;
    for (uint16_t i = 0; i < size; ++i)
    {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8; ++bit)
        {
            crc = static_cast<uint16_t>((crc >> 1) ^ ((crc & 1U) ? 0xA001U : 0U));
        }
    }
    return crc;
}

bool RepeaterConverter::checkCRC(const uint8_t *data, uint16_t size)
{
    return size >= 2 && calculateCRC(data, size - 2) ==
           (data[size - 2] | (data[size - 1] << 8));
}

void RepeaterConverter::receiveUSB()
{
    const int32_t count = CDC_Read_FS(rx + rxSize, static_cast<uint16_t>(sizeof(rx) - rxSize));
    if (count < 0)
    {
        rxSize = 0;
        responseSize = 0;
    }
    else if (count > 0)
    {
        rxSize += static_cast<uint16_t>(count);
        lastRxTick = HAL_GetTick();
    }
}

uint16_t RepeaterConverter::readRegister(const Settings &source, uint16_t address)
{
    switch (address)
    {
        case 0x0000: return source.deviceAddress;
        case 0x0001: return static_cast<uint16_t>(source.interfaceA);
        case 0x0002: return static_cast<uint16_t>(source.interfaceB);
        case 0x0003: return static_cast<uint16_t>(source.rs232.baudRate);
        case 0x0004: return source.rs232.wordLength;
        case 0x0005: return static_cast<uint16_t>(source.rs232.parity);
        case 0x0006: return source.rs232.stopBits;
        case 0x0007: return static_cast<uint16_t>(source.rs485.baudRate);
        case 0x0008: return source.rs485.wordLength;
        case 0x0009: return static_cast<uint16_t>(source.rs485.parity);
        case 0x000A: return source.rs485.stopBits;
        default:     return 0; // Range checked by readHoldingRegisters.
    }
}

bool RepeaterConverter::validateRegister(uint16_t address, uint16_t value)
{
    // Reject a nonzero high byte before converting to an 8-bit enum.
    if (value > UINT8_MAX)
    {
        return false;
    }

    switch (address)
    {
        case 0x0000: return value >= 1 && value <= 247;
        case 0x0001:
        case 0x0002: return value >= static_cast<uint16_t>(Interface::RS232) &&
                            value <= static_cast<uint16_t>(Interface::WiFi);
        case 0x0003:
        case 0x0007: return value <= static_cast<uint16_t>(BaudRate::BR115200);
        case 0x0004:
        case 0x0008: return value == 8 || value == 9;
        case 0x0005:
        case 0x0009: return value <= static_cast<uint16_t>(Parity::Odd);
        case 0x0006:
        case 0x000A: return value == 1 || value == 2;
        default:     return false;
    }
}

void RepeaterConverter::writeRegister(Settings &target, uint16_t address, uint8_t data)
{
    switch (address)
    {
        case 0x0000: target.deviceAddress = data; break;
        case 0x0001: target.interfaceA = static_cast<Interface>(data); break;
        case 0x0002: target.interfaceB = static_cast<Interface>(data); break;
        case 0x0003: target.rs232.baudRate = static_cast<BaudRate>(data); break;
        case 0x0004: target.rs232.wordLength = data; break;
        case 0x0005: target.rs232.parity = static_cast<Parity>(data); break;
        case 0x0006: target.rs232.stopBits = data; break;
        case 0x0007: target.rs485.baudRate = static_cast<BaudRate>(data); break;
        case 0x0008: target.rs485.wordLength = data; break;
        case 0x0009: target.rs485.parity = static_cast<Parity>(data); break;
        case 0x000A: target.rs485.stopBits = data; break;
    }
}

void RepeaterConverter::writeRegisters(const uint8_t *request)
{
    const uint8_t function = request[1];
    const uint16_t start = readBE(request + 2);
    uint16_t count = 1;
    const uint8_t *values = request + 4;
    if (function == 0x10)
    {
        count = readBE(request + 4);
        if (count == 0 || count > 123 || request[6] != 2 * count)
        {
            exception(function, 0x03);
            return;
        }
        values = request + 7;
    }
    if (start + count > registerCount)
    {
        exception(function, 0x02);
        return;
    }

    Settings next = settings;
    for (uint16_t i = 0; i < count; ++i)
    {
        const uint16_t value = readBE(values + 2 * i);
        if (!validateRegister(start + i, value))
        {
            exception(function, 0x03);
            return;
        }
        writeRegister(next, start + i, static_cast<uint8_t>(value));
    }

    // Validate the final pair so one request can swap A and B.
    if (!checkInterfaces(next.interfaceA, next.interfaceB))
    {
        exception(function, 0x03);
        return;
    }
    const uint8_t error = applyUartSettings(next);
    if (error != 0)
    {
        exception(function, error);
        return;
    }
    // Commit RAM only after both UARTs are configured. Flash still requires 0x41.
    settings = next;

    // Both replies echo the original address and start, then value (06) or count (10).
    memcpy(response, request, 6);
    responseSize = 8;
}

void RepeaterConverter::exception(uint8_t function, uint8_t code)
{
    response[0] = settings.deviceAddress;
    response[1] = function | 0x80U;
    response[2] = code;
    responseSize = 5;
}

void RepeaterConverter::readHoldingRegisters(const uint8_t *request)
{
    const uint16_t start = readBE(request + 2);
    const uint16_t count = readBE(request + 4);
    if (count == 0 || count > 125)
    {
        exception(0x03, 0x03); // Illegal data value
        return;
    }
    if (start + count > registerCount)
    {
        exception(0x03, 0x02); // Illegal data address
        return;
    }

    response[0] = settings.deviceAddress;
    response[1] = 0x03;
    response[2] = static_cast<uint8_t>(2 * count);
    for (uint16_t i = 0; i < count; ++i)
    {
        const uint16_t value = readRegister(settings, start + i);
        response[3 + 2 * i] = static_cast<uint8_t>(value >> 8);
        response[4 + 2 * i] = static_cast<uint8_t>(value);
    }
    responseSize = 5 + response[2];
}

void RepeaterConverter::sendResponse()
{
    if (CDC_Transmit_FS(response, responseSize) == USBD_OK)
    {
        responseSize = 0;
    }
}

void RepeaterConverter::process()
{
    receiveUSB();
    if (responseSize != 0)
    {
        sendResponse(); // Retry after a busy IN endpoint without losing the next request.
        return;
    }

    uint16_t offset = 0;
    while (rxSize - offset >= 8)
    {
        const uint8_t *request = rx + offset;
        // 0x10 has a seven-byte header, a variable payload and a two-byte CRC.
        const uint16_t size = request[1] == 0x10 ? 9 + request[6] : 8;
        if (size > maxFrameSize)
        {
            ++offset;
            continue;
        }
        if (rxSize - offset < size)
        {
            break;
        }
        if (!checkCRC(request, size))
        {
            ++offset; // Search for the next frame after a corrupt or truncated request.
            continue;
        }

        offset += size;
        if (request[0] != settings.deviceAddress)
        {
            continue;
        }
        if (request[1] == 0x03)
        {
						HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
            readHoldingRegisters(request);
        }
        else if (request[1] == 0x06 || request[1] == 0x10)
        {
						HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
            writeRegisters(request);
        }
        else if (request[1] == saveFunction)
        {
            // Same eight-byte frame as 0x06, with four reserved zero bytes.
            if (readBE(request + 2) != 0 || readBE(request + 4) != 0)
            {
                exception(saveFunction, 0x03);
            }
            else if (!saveSettings())
            {
                exception(saveFunction, 0x04);
            }
            else
            {
                memcpy(response, request, 6);
                responseSize = 8;
            }
        }
        else
        {
            exception(request[1], 0x01); // Illegal function
        }
        const uint16_t crc = calculateCRC(response, responseSize - 2);
        response[responseSize - 2] = static_cast<uint8_t>(crc);
        response[responseSize - 1] = static_cast<uint8_t>(crc >> 8);
        break;
    }

    if (offset != 0)
    {
        rxSize -= offset;
        memmove(rx, rx + offset, rxSize);
    }
    if (responseSize != 0)
    {
        sendResponse();
    }
    else if (rxSize != 0 && HAL_GetTick() - lastRxTick >= fragmentTimeoutMs)
    {
        rxSize = 0;
    }
}
