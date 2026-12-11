#ifndef CONFIGURATION_H
#define CONFIGURATION_H

#include <stdio.h>
#include "../remora-hal/platform_configuration.h" // See note below for how to build this file

namespace Config {
    constexpr uint32_t pruBaseFreq = 40000;        // PRU Base thread ISR update frequency (hz)
    constexpr uint32_t pruServoFreq = 1000;        // PRU Servo thread ISR update frequency (hz)
    constexpr uint32_t oversample = 3;
    constexpr uint32_t swBaudRate = 19200;         // Software serial baud rate
    constexpr uint32_t pruSerialFreq = swBaudRate * oversample;

    constexpr uint32_t stepBit = 22;               // Bit location in DDS accum
    constexpr uint32_t stepMask = (1L << stepBit);

    // ---- Packet layout (protocol version 2, 128 bytes) — see data.h ----
    constexpr uint32_t joints = 8;                 // Number of joints (stepgen)
    constexpr uint32_t variables = 16;             // Number of host -> board set points
    constexpr uint32_t processVariables = 12;      // Number of board -> host process variables
    constexpr uint32_t encoders = 8;               // Number of int32 encoder count slots
    constexpr uint32_t digitalBits = 32;           // Number of input bits and output bits

    // Packet headers.  These differ from the 64-byte protocol on purpose, so a
    // host component built for the old layout is rejected at the header check
    // instead of misreading a 128-byte packet.
    constexpr uint32_t pruRead  = 0x72643032;      // "rd02" host -> board: request data
    constexpr uint32_t pruWrite = 0x77723032;      // "wr02" host -> board: new command data
    constexpr uint32_t pruData  = 0x64743032;      // "dt02" board -> host: data
    constexpr uint32_t pruAcknowledge = 0x616b3032;// "ak02" board -> host: write acknowledged (Ethernet)

    // Host -> board flags byte
    constexpr uint8_t flagHostEnable = 0x01;       // host allows outputs to leave their safe state

    // IRQ priorities
    constexpr uint32_t baseThreadIrqPriority = 1;
    constexpr uint32_t servoThreadIrqPriority = 2;
    constexpr uint32_t serialThreadIrqPriority = 3;
    constexpr uint32_t spiDmaTxIrqPriority = 4;
    constexpr uint32_t spiDmaRxIrqPriority = 5;
    constexpr uint32_t spiNssIrqPriority = 6;
    constexpr uint32_t qeiIndexPriority = 7;

    // Serial configuration
    constexpr uint32_t pcBaud = 115200;            // UART baudrate

    // Communication watchdog: if no valid packet arrives for this long the
    // board drops to its safe state (PWM safe duty, outputs off, stepgens disabled).
    // 50 ms: compromise between reaching the safe state quickly if the host
    // stalls and nuisance trips from host latency spikes.
    constexpr uint32_t commsTimeoutMs = 50;

    // Hardware watchdog: resets the chip if Core 0's main loop, the servo
    // thread or Core 1's comms loop stops running for this long.  A reset
    // releases every GPIO, which drops the drive-enable interlock (SV-P GP2).
    // Must exceed the longest flash sector erase (~400 ms worst case; the
    // erase code feeds before each sector).
    constexpr uint32_t watchdogTimeoutMs = 500;

    // Packet size (SPI transfer length and UDP payload length)
    constexpr uint32_t dataBuffSize = 128;
    constexpr uint32_t crcOffset = dataBuffSize - 4;

    
    #ifdef ETH_CTRL
    // Network configuration for Ethernet version 
    constexpr uint8_t ip_address[4] = {10, 10, 10, 10};
    constexpr uint8_t subnet_mask[4] = {255, 255, 255, 0};
    constexpr uint8_t gateway[4] = {10, 10, 10, 1};    
    #endif

    // Default blinky program for non spi config
    constexpr char defaultConfig[] = {
        0x7B, 0x0A, 0x09, 0x22, 0x42, 0x6F, 0x61, 0x72, 0x64, 0x22, 0x3A, 0x20,
        0x22, 0x52, 0x65, 0x6D, 0x6F, 0x72, 0x61, 0x22, 0x2C, 0x0A, 0x09, 0x22,
        0x4D, 0x6F, 0x64, 0x75, 0x6C, 0x65, 0x73, 0x22, 0x3A, 0x5B, 0x0A, 0x09,
        0x7B, 0x0A, 0x09, 0x22, 0x54, 0x68, 0x72, 0x65, 0x61, 0x64, 0x22, 0x3A,
        0x20, 0x22, 0x53, 0x65, 0x72, 0x76, 0x6F, 0x22, 0x2C, 0x0A, 0x09, 0x22,
        0x54, 0x79, 0x70, 0x65, 0x22, 0x3A, 0x20, 0x22, 0x42, 0x6C, 0x69, 0x6E,
        0x6B, 0x22, 0x2C, 0x0A, 0x09, 0x09, 0x22, 0x43, 0x6F, 0x6D, 0x6D, 0x65,
        0x6E, 0x74, 0x22, 0x3A, 0x09, 0x09, 0x09, 0x22, 0x42, 0x6C, 0x69, 0x6E,
        0x6B, 0x79, 0x22, 0x2C, 0x0A, 0x09, 0x09, 0x22, 0x50, 0x69, 0x6E, 0x22,
        0x3A, 0x09, 0x09, 0x09, 0x09, 0x22, 0x50, 0x42, 0x5F, 0x30, 0x22, 0x2C,
        0x0A, 0x09, 0x09, 0x22, 0x46, 0x72, 0x65, 0x71, 0x75, 0x65, 0x6E, 0x63,
        0x79, 0x22, 0x3A, 0x20, 0x09, 0x09, 0x34, 0x0A, 0x09, 0x7D, 0x0A, 0x09,
        0x5D, 0x0A, 0x7D
    };


    /*  Default file config: 
    {
        "Board": "Remora",
        "Modules":[
        {
        "Thread": "Servo",
        "Type": "Blink",
            "Comment":			"Blinky",
            "Pin":				"PB_0",
            "Frequency": 		4
        }
        ]
    }   
    */ 
}

/* 
Explanation of Platform_Configuration file:

Some of the hardware specific implementation details cannot be set at the abstract Remora-Core level.
They need to be implemented depending on your specific Hardware requirements. 
For example the memory locations of where the JSON file is stored in FLASH for ethernet builds 

Example ../remora-hal/platform_configuration.h file
-------------------------------

#ifndef PLATFORM_CONFIGURATION_H
#define PLATFORM_CONFIGURATION_H

#include "stm32f4xx.h"      // Example of STM build, replace with your vendors HAL header file

#include <cstdint>

extern "C" {
    extern const uint8_t _ls_json_upload_start;
    extern const uint8_t _ls_json_upload_end;
    extern const uint8_t _ls_json_storage_start;
    extern const uint8_t _ls_json_storage_end;
    extern const uint8_t _ls_json_upload_sector;
    extern const uint8_t _ls_json_storage_sector;     
}

namespace Platform_Config {
    const std::uintptr_t JSON_upload_start_address  = reinterpret_cast<std::uintptr_t>(&_ls_json_upload_start);  // in this example, these can be pulled from the LinkerScript, which may or may not be feasible in your platform choice. 
    const std::uintptr_t JSON_upload_end_address    = reinterpret_cast<std::uintptr_t>(&_ls_json_upload_end);

    const std::uintptr_t JSON_storage_start_address = reinterpret_cast<std::uintptr_t>(&_ls_json_storage_start);
    const std::uintptr_t JSON_storage_end_address   = reinterpret_cast<std::uintptr_t>(&_ls_json_storage_end);

    const uint32_t JSON_Config_Upload_Sector        = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(&_ls_json_upload_sector));      // this is a bit finnicky beacuse the linker scripts store numeric addresses only, not values
    const uint32_t JSON_Config_Storage_Sector       = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(&_ls_json_storage_sector));     // also the need for 32 bit integer here to store a value from 0-8 is deliberate....
}
#endif


*/

#endif