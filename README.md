# Fieldbus networks

Tasks/Projects from WUT course "Fieldbus Networks Design"

---

## 1. Modbus RTU CRC 

Tabular implementation of the **CRC-16 algorithm** used in Modbus RTU communication. CRC (Cyclic Redundancy Check) is an error-detection code widely used in serial and industrial protocols to ensure data integrity.
Program inputs byte compination (up to 256 bytes) and number of repetitions and returns calculated CRC sum and time of execution.

Compilation and launch using GCC (for best performance use `-O3` flag):
```bash
g++ -O3 modbus_rtu_crc.cpp -o modbus_rtu_crc
.\modbus_rtu_crc
```

---

## 2. Modbus RTU Master-Slave communication

Applications for bidirectional communication with LED-3B seven-segment displays using Modbus RTU over RS-485. Includes a counter app and a Modbus network scanner (sniffer).

### Features:

### Counter application
- Up/down counting with configurable range
- Static display of a specific number (-999 to 999)
- 0.5s update rate (500 ms)
- Graceful shutdown with Ctrl+C

### Network scanner (sniffer)
- Scans Modbus addresses (default 1–247)
- Tests baud rates: 4800, 9600, 19200, 38400, 57600, 115200
- Tests parity: None, Even, Odd
- Detects supported function codes: 0x03, 0x04, 0x06, 0x10
- Quick scan mode for common settings

| File | Description |
|------|-------------|
| `header/modbus_common.h` | SerialPort, ModbusRTU, LEDDisplay classes + CRC16 |
| `counter.cpp` | Counter app (up/down/static) |
| `sniffer.cpp` | Network scanner for device detection |

### Requirements

Hardware:
- LED-3B (3-digit) display
- USB–RS-485 converter
- 24V DC power supply (0.5A)
- RS-485 A/B wiring

### Launching

Compilation (windows):
```bash
g++ -o counter.exe counter.cpp -Iheader -std=c++11
g++ -o sniffer.exe sniffer.cpp -Iheader -std=c++11
```
Usage (windows):
```bash
counter.exe <port> [mode] [start] [end]
sniffer.exe <port> [options]
```

Sniffer options:
- -q quick scan (9600 baud, stop at first device)
- -s <start> start address (default 1)
- -e <end> end address (default 247)
- -v verbose output (default on)

Examples (windows):
```bash
counter.exe COM3
counter.exe COM3 down
counter.exe COM3 up 0 100
counter.exe COM3 static 123
sniffer.exe COM3
sniffer.exe COM3 -q
sniffer.exe COM3 -s 1 -e 10
```

---

## 3. IEEE-754 conversion (converter.cpp)

Windows GUI utility that converts between a custom 32-bit internal format and IEEE 754 float32.
Input is a binary string (max 32 bits) and the output shows BIN/HEX and, for IEEE, the float value.

Internal format layout:
- [31..24] = E' (biased exponent)
- [23] = S (sign)
- [22..0] = F (fraction)
IEEE mapping uses E = E' - 1. Zero maps to 0x00000000. Inf/NaN is rejected.

Compilation (Windows, MSVC):
```bash
cl /EHsc /DUNICODE /D_UNICODE converter.cpp user32.lib gdi32.lib
```

Compilation (MinGW):
```bash
g++ -municode converter.cpp -o converter.exe
```


