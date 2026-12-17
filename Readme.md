# STM32F411CEU6 Modbus TCP/IP Environmental Sensor (W5500)

## Overview

An industrial-grade Modbus TCP/IP environmental monitoring node built on an **STM32F411CEU6** host MCU (running a custom Modbus TCP Server/Slave stack) and a **W5500** hardwired TCP/IP Ethernet controller.

Instead of relying on black-box third-party protocol stacks, this project implements the complete Modbus TCP frame parser, multi-task bus anti-deadlock protection, internal Flash wear-leveling storage, and industrial fault-diagnosis/self-healing logic from scratch.

### Supported Modbus Function Codes

| Function Code | Name | Description |
| :---: | :--- | :--- |
| `0x01` | Read Coils | Read Digital Outputs (DO) |
| `0x02` | Read Discrete Inputs | Read Digital Inputs (DI) |
| `0x03` | Read Holding Registers | Read Analog Outputs / Configuration (AO) |
| `0x04` | Read Input Registers | Read Analog Inputs / Sensor Data & Diagnostics (AI) |
| `0x05` | Write Single Coil | Write a single Digital Output (DO) |
| `0x06` | Write Single Register | Write a single Holding Register (AO) with range validation |
| `0x0F` (15) | Write Multiple Coils | Write multiple Digital Outputs (DO) |
| `0x10` (16) | Write Multiple Registers | Atomic batch write to Holding Registers (AO) |

### Exception Handling & Protocol Validation

| Exception Code | Name | Trigger Condition |
| :---: | :--- | :--- |
| `0x02` | Illegal Data Address | Requested register address is out of bounds |
| `0x03` | Illegal Data Value | Invalid register quantity or out-of-range write value |
| `0x04` | Slave Device Failure | Internal hardware or Flash programming fault |
| — | MBAP Header Validation | Malformed MBAP headers are detected and rejected |

---

## FreeRTOS Task Architecture

| Task Name | Priority | Responsibility |
| :--- | :---: | :--- |
| `Task_Modbus_Command_Exec` | 13 | Executes system commands written to `AO_SYS_COMMAND` (see below) |
| `Task_Fetch_TRH` | 8 | Polls temperature and humidity data from the SHT31 sensor via I2C |
| `Task_Modbus_Input_Refresh` | 8 | Refreshes calibrated `AI` values and scans hardware `DI` states |
| `Task_Modbus_Rounding` | 7 | Handles W5500 socket state machine, Modbus frame parsing, and responses |
| `Task_OLED` *(Optional)* | — | Displays current IP address, socket connection state, temperature, and humidity |

### System Commands (`AO_SYS_COMMAND`)

| Command Macro | Hex Value | Action |
| :--- | :---: | :--- |
| `CMD_CLEAR_LATCHED_FAULTS` | `0x0001` | Clears latched diagnostic flags in `AI` System Status |
| `CMD_SAVE_AND_REBOOT` | `0x55AA` | Commits current RAM configuration to Flash (wear-leveled) and reboots |
| `CMD_FACTORY_RESET` | `0xAA55` | Restores factory default configuration and reboots |

---

## Hardware Specifications

* **MCU:** STM32F411CEU6 (ARM Cortex-M4, 100 MHz, 512 KB Flash, 128 KB RAM)
* **Ethernet:** W5500 (Hardware IPv4 TCP/IP stack via SPI)
* **Sensor:** SHT31 (Temperature & Humidity via I2C with CRC-8 verification)
* **Display (Optional):** SH1106 OLED (via I2C)

### Wiring Diagrams

* **W5500 (SPI):**
  ![W5500 Wiring Diagram](Diagram.svg)
* **SHT31 & SH1106 OLED (Shared I2C Bus):**
  ![SHT31 and OLED Wiring Diagram](Diagram%201.svg)

---

## Boot & Initialization Sequence

1. **Flash Scan:** Searches the internal Flash storage sector for the latest wear-leveled configuration record.
2. **Integrity Verification:** Validates the record using CRC-16 to detect data corruption (falls back to factory defaults on failure).
3. **Configuration Load:** Loads validated parameters into RAM and initializes the Modbus `AO` register map.
4. **Network Initialization:** Calls `W5500_Init()` to apply IP, Subnet Mask, Gateway, and DNS settings.
5. **RTOS Scheduler Start:** Spawns `Task_Modbus_Rounding`, `Task_OLED`, `Task_Fetch_TRH`, `Task_Modbus_Input_Refresh`, and `Task_Modbus_Command_Exec`.

---

## User Manual & Register Map

### Digital I/O (`DI` / `DO`)

* **DI (Discrete Inputs):** Mapped to GPIO pins `PB0`–`PB3`.
* **DO (Coils):** Drives corresponding GPIO pins `PB4`–`PB7`.

### Input Registers (`AI` — Read Only)

| Address | Name | Format / Scaling | Description |
| :---: | :--- | :--- | :--- |
| `0x00` | `AI_TEM` | `int16_t`, 0.1 °C / LSB | Calibrated temperature (`Raw + TEM_OFFSET`) |
| `0x01` | `AI_HUMI` | `uint16_t`, 0.1 %RH / LSB | Calibrated relative humidity (`Raw + HUMI_OFFSET`, clamped 0–100%) |
| `0x3F` | `AI_SYS_STATUS` | `uint16_t` Bitmask | System fault and diagnostic flags (see bitmask table below) |

#### System Status Bitmask (`AI` `0x3F`)

| Bit | Macro | Description |
| :---: | :--- | :--- |
| `0` (`1U << 0`) | `ERR_FLASH_CFG_CORRUPT` | Stored Flash configuration header/structure is corrupted |
| `1` (`1U << 1`) | `ERR_FLASH_CFG_OOB` | Stored Flash configuration values are out of bounds |
| `2` (`1U << 2`) | `ERR_FLASH_CRC_MISMATCH` | Flash CRC-16 verification failed |
| `3` (`1U << 3`) | `STS_CFG_FALLBACK_DEFAULT` | System booted using factory default settings |
| `4` (`1U << 4`) | `ERR_FLASH_PROGRAM_FAIL` | Flash erase/write operation failed |
| `5` (`1U << 5`) | `ERR_SYS_IWDG_RESET` | Last reset was triggered by the Independent Watchdog (IWDG) |
| `6` (`1U << 6`) | `ERR_SYS_BOR_RESET` | Last reset was triggered by Brown-Out Reset (BOR) |
| `8` (`1U << 8`) | `ERR_SHT31_COMM_TIMEOUT` | I2C communication timeout with SHT31 sensor |
| `9` (`1U << 9`) | `ERR_SHT31_CRC_FAIL` | SHT31 measurement CRC-8 check failed |

### Holding Registers (`AO` — Read / Write)

| Address | Name | Description |
| :---: | :--- | :--- |
| `0x00`–`0x01` | `IP_ADD_LO` / `IP_ADD_HI` | Device IPv4 address (2 bytes per register) |
| `0x02`–`0x03` | `SUBNET_MASK_LO` / `SUBNET_MASK_HI` | Subnet mask |
| `0x04`–`0x05` | `GATEWAY_LO` / `GATEWAY_HI` | Default gateway |
| `0x06`–`0x07` | `DNS_LO` / `DNS_HI` | DNS server address |
| `0x08` | `TCP_PORT` | Modbus TCP listening port (default: `502`) |
| `0x09` | `SENSOR_ADD` | Modbus Unit ID / Slave address |
| `0x10` | `TEM_OFFSET` | Temperature single-point calibration offset (`int16_t`, 0.1 °C / LSB) |
| `0x11` | `HUMI_OFFSET` | Humidity single-point calibration offset (`int16_t`, 0.1 %RH / LSB) |
| `0x20` | `TEM_ALARM_HI` | High temperature alarm threshold (`int16_t`, 0.1 °C / LSB) |
| `0x21` | `TEM_ALARM_LO` | Low temperature alarm threshold (`int16_t`, 0.1 °C / LSB) |
| `0x22` | `TEM_ALARM_HYSTERESIS` | Temperature alarm hysteresis (`uint16_t`, 0.1 °C / LSB) |
| `0x23` | `HUMI_ALARM_HI` | High humidity alarm threshold (`uint16_t`, 0.1 %RH / LSB) |
| `0x24` | `HUMI_ALARM_LO` | Low humidity alarm threshold (`uint16_t`, 0.1 %RH / LSB) |
| `0x25` | `HUMI_ALARM_HYSTERESIS` | Humidity alarm hysteresis (`uint16_t`, 0.1 %RH / LSB) |
| `0x30` | `OLED_BRIGHTNESS` | OLED contrast/brightness (`0`–`255`) |
| `0x3F` | `SYS_COMMAND` | System control register (see System Commands above) |

---

## Factory Default Configuration

| Parameter | Default Value |
| :--- | :--- |
| **IP Address** | `192.168.1.222` |
| **Subnet Mask** | `255.255.255.0` |
| **Gateway** | `192.168.1.1` |
| **DNS Server** | `8.8.8.8` |
| **TCP Port** | `502` (`TCPIP_PORT`) |
| **Sensor Unit ID** | `0xFF` (`255`) |
| **OLED Brightness** | `255` (Maximum) |

All factory defaults can be customized at compile time in `Middleware/Modbus_proto/Modbus_proto.c`:

```c
const Firmware_Info_TypeDef Firmware_Info_Default_Flash_Struct
    __attribute__((section(".ARM.__at_" STR(FIRM_WARE_ADD)))) =
{
    .version = VERSION,
#ifdef TCPIP
    .ip = {192, 168, 1, 222},
    .sn = {255, 255, 255, 0},
    .gw = {192, 168, 1, 1},
    .dns = {8, 8, 8, 8},
    .tcpip_port = TCPIP_PORT,
#endif
    .sensor_add = SENSOR_DEFAULT_ADD,
    .oled_brightness = 255,
    .Flash_CRC = 0x4834,
};
```

> [!IMPORTANT]
> **CRC-16 Recalculation Required:** Whenever you modify `Firmware_Info_Default_Flash_Struct`, you **must** recalculate and update `.Flash_CRC`.
> * **Algorithm:** CRC-16 with polynomial `0x0625`.
> * **Memory Layout:** All uninitialized struct members must be explicitly treated as `0` and included in exact struct member order during CRC calculation.
> * **Helper Utility:** A Linux-based CRC calculator is provided at `test/CRC16_Calcu/CRC16_Calcu.c`.

---

## Toolchain & Testing

* **IDE:** Keil MDK-ARM (µVision 5)
* **Compiler:** ARM Compiler Version 6 (AC6)
* **Debugger / Programmer:** ST-Link (SWD interface)
* **Test Suite:** A standalone Linux C client for verifying PC-to-sensor Modbus TCP communication is located at `test/modbus_test_0.c`.
 ![[Pasted image 20261216111535.png]]
![[Pasted image 20261216112220.png]]


---

## Quick Start

1. **Build & Flash**
   * Open the Keil µVision 5 project file, verify that **ARM Compiler Version 6** is selected in *Options for Target*, and compile the firmware.
   * Connect the STM32F411CEU6 via ST-Link (SWD) and flash the binary.
2. **Network Setup**
   * Connect the W5500 Ethernet port to your PC directly or via a router on the `192.168.1.x` subnet.
   * If connecting directly to a PC, configure your PC's Ethernet adapter with a static IP in the same subnet (e.g., `192.168.1.10`, mask `255.255.255.0`).
3. **Verify Connection**
   * Ping `192.168.1.222` to confirm Layer-3 reachability.
   * Connect using any Modbus TCP master tool (e.g., **Modbus Poll**) on port `502`, or compile and run the included test client on Linux:
     ```bash
     gcc test/modbus_test_0.c -o modbus_test
     ./modbus_test
     ```
4. **Modify & Save Parameters (Optional)**
   * Write your desired network or calibration settings to the corresponding `AO` registers.
   * Write `0x55AA` to `AO` register `0x3F` (`SYS_COMMAND`) to save settings to internal Flash and reboot.