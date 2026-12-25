#include "RepeaterConverter.h"
#include "stm32f1xx_hal.h"
#include <stddef.h>
#include <string.h>

namespace
{
// STM32F103C8: Keil IROM1 ends just before these two pages.
static_assert(FLASH_PAGE_SIZE == 1024, "Expected 1 KiB Flash pages");
constexpr uint32_t firstPage = FLASH_BASE + 0xF800U;
constexpr uint32_t secondPage = firstPage + FLASH_PAGE_SIZE;
constexpr uint32_t storageEnd = secondPage + FLASH_PAGE_SIZE;
constexpr uint16_t formatVersion = 1;
constexpr uint16_t committed = 0x5243;

// Persist register values in address order, independent of the C++ Settings layout.
struct Record
{
    uint32_t sequence;
    uint16_t version;
    uint16_t values[11];
    uint16_t crc;
    uint16_t marker;
};

static_assert(sizeof(Record) == 32 && offsetof(Record, marker) == 30,
              "The commit marker must be the last half-word");

bool isBlank(uint32_t address, uint32_t size)
{
    const volatile uint16_t *p = reinterpret_cast<const volatile uint16_t *>(address);
    for (uint32_t i = 0; i < size / 2; ++i)
    {
        if (p[i] != 0xFFFFU)
        {
            return false;
        }
    }
    return true;
}

uint32_t nextAddress(uint32_t last)
{
    if (last == 0)
    {
        return firstPage;
    }

    // Skip incomplete writes. Never erase the page holding the current record.
    const uint32_t end = last < secondPage ? secondPage : storageEnd;
    for (uint32_t address = last + sizeof(Record); address < end; address += sizeof(Record))
    {
        if (isBlank(address, sizeof(Record)))
        {
            return address;
        }
    }
    return last < secondPage ? secondPage : firstPage;
}

bool programRecord(uint32_t address, const Record &record)
{
    if ((address == firstPage || address == secondPage) && !isBlank(address, FLASH_PAGE_SIZE))
    {
        FLASH_EraseInitTypeDef erase = {};
        erase.TypeErase = FLASH_TYPEERASE_PAGES;
        erase.Banks = FLASH_BANK_1;
        erase.PageAddress = address;
        erase.NbPages = 1;
        uint32_t pageError = 0;
        if (HAL_FLASHEx_Erase(&erase, &pageError) != HAL_OK || !isBlank(address, FLASH_PAGE_SIZE))
        {
            return false;
        }
    }

    // Verify each half-word before advancing, committing the marker last.
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(&record);
    for (uint32_t offset = 0; offset < sizeof(Record); offset += 2)
    {
        uint16_t value;
        memcpy(&value, bytes + offset, sizeof(value));
        if (value != 0xFFFFU &&
            HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, address + offset, value) != HAL_OK)
        {
            return false;
        }
        if (*reinterpret_cast<const volatile uint16_t *>(address + offset) != value)
        {
            return false;
        }
    }
    return true;
}
}

void RepeaterConverter::loadSettings()
{
    static_assert(sizeof(Record::values) == registerCount * sizeof(uint16_t),
                  "Update the Flash format when changing the register map");
    settings = Settings{};
    lastRecordAddress = 0;
    settingsSequence = 0;
    for (uint32_t address = firstPage; address < storageEnd; address += sizeof(Record))
    {
        Record record;
        memcpy(&record, reinterpret_cast<const void *>(address), sizeof(record));
        if (record.marker != committed || record.version != formatVersion ||
            calculateCRC(reinterpret_cast<const uint8_t *>(&record), offsetof(Record, crc)) != record.crc)
        {
            continue;
        }
        // Unsigned distance preserves the ordering when the sequence wraps.
        const uint32_t distance = record.sequence - settingsSequence;
        if (lastRecordAddress != 0 && (distance == 0 || distance >= 0x80000000U))
        {
            continue;
        }

        Settings candidate;
        bool valid = true;
        for (uint16_t i = 0; i < registerCount; ++i)
        {
            if (!validateRegister(i, record.values[i]))
            {
                valid = false;
                break;
            }
            writeRegister(candidate, i, static_cast<uint8_t>(record.values[i]));
        }
        if (valid && checkInterfaces(candidate.interfaceA, candidate.interfaceB))
        {
            settings = candidate;
            lastRecordAddress = address;
            settingsSequence = record.sequence;
        }
    }
}

bool RepeaterConverter::saveSettings()
{
    Record record = {};
    record.sequence = settingsSequence + 1U;
    record.version = formatVersion;
    for (uint16_t i = 0; i < registerCount; ++i)
    {
        record.values[i] = readRegister(settings, i);
    }

    // A retry or a change reverted in RAM should not consume a Flash slot.
    if (lastRecordAddress != 0)
    {
        Record previous;
        memcpy(&previous, reinterpret_cast<const void *>(lastRecordAddress), sizeof(previous));
        if (previous.marker == committed && previous.version == formatVersion &&
            previous.sequence == settingsSequence &&
            memcmp(previous.values, record.values, sizeof(record.values)) == 0 &&
            calculateCRC(reinterpret_cast<const uint8_t *>(&previous), offsetof(Record, crc)) == previous.crc)
        {
            return true;
        }
    }
    record.crc = calculateCRC(reinterpret_cast<const uint8_t *>(&record), offsetof(Record, crc));
    record.marker = committed;

    const uint32_t address = nextAddress(lastRecordAddress);
    if (HAL_FLASH_Unlock() != HAL_OK)
    {
        return false;
    }
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_PGERR | FLASH_FLAG_WRPERR);
    const bool saved = programRecord(address, record);
    HAL_FLASH_Lock();
    if (saved)
    {
        lastRecordAddress = address;
        settingsSequence = record.sequence;
    }
    return saved;
}
