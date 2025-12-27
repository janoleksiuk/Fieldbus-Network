// modbus_common.h - Common library for Modbus RTU communication
// Used by both counter and sniffer applications

#ifndef MODBUS_COMMON_H
#define MODBUS_COMMON_H

#include <iostream>
#include <vector>
#include <cstring>

#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#include <termios.h>
#endif

// CRC16 calculation for Modbus RTU
inline uint16_t calculateCRC16(const uint8_t* data, size_t len) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int j = 0; j < 8; j++) {
            if (crc & 0x0001) {
                crc = (crc >> 1) ^ 0xA001;
            } else {
                crc >>= 1;
            }
        }
    }
    return crc;
}

// Serial port handler class
class SerialPort {
private:
#ifdef _WIN32
    HANDLE hSerial;
#else
    int fd;
#endif
    std::string port;
    int baudRate;
    char parity;

public:
    SerialPort(const std::string& portName) : port(portName), baudRate(9600), parity('N') {
#ifdef _WIN32
        hSerial = INVALID_HANDLE_VALUE;
#else
        fd = -1;
#endif
    }

    ~SerialPort() {
        close();
    }

    bool open(int baud = 9600, char par = 'N') {
        baudRate = baud;
        parity = par;

#ifdef _WIN32
        hSerial = CreateFileA(port.c_str(), GENERIC_READ | GENERIC_WRITE, 0, NULL,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        
        if (hSerial == INVALID_HANDLE_VALUE) {
            return false;
        }

        DCB dcbSerialParams = {0};
        dcbSerialParams.DCBlength = sizeof(dcbSerialParams);
        
        if (!GetCommState(hSerial, &dcbSerialParams)) {
            CloseHandle(hSerial);
            return false;
        }

        dcbSerialParams.BaudRate = baud;
        dcbSerialParams.ByteSize = 8;
        dcbSerialParams.StopBits = ONESTOPBIT;
        dcbSerialParams.Parity = (par == 'E') ? EVENPARITY : (par == 'O') ? ODDPARITY : NOPARITY;

        if (!SetCommState(hSerial, &dcbSerialParams)) {
            CloseHandle(hSerial);
            return false;
        }

        COMMTIMEOUTS timeouts = {0};
        timeouts.ReadIntervalTimeout = 50;
        timeouts.ReadTotalTimeoutConstant = 100;
        timeouts.ReadTotalTimeoutMultiplier = 10;
        timeouts.WriteTotalTimeoutConstant = 50;
        timeouts.WriteTotalTimeoutMultiplier = 10;
        
        SetCommTimeouts(hSerial, &timeouts);
#else
        fd = ::open(port.c_str(), O_RDWR | O_NOCTTY | O_SYNC);
        if (fd < 0) {
            return false;
        }

        struct termios tty;
        memset(&tty, 0, sizeof(tty));
        
        if (tcgetattr(fd, &tty) != 0) {
            ::close(fd);
            return false;
        }

        speed_t speed = B9600;
        switch(baud) {
            case 4800: speed = B4800; break;
            case 9600: speed = B9600; break;
            case 19200: speed = B19200; break;
            case 38400: speed = B38400; break;
            case 57600: speed = B57600; break;
            case 115200: speed = B115200; break;
        }

        cfsetospeed(&tty, speed);
        cfsetispeed(&tty, speed);

        tty.c_cflag = (tty.c_cflag & ~CSIZE) | CS8;
        tty.c_iflag &= ~IGNBRK;
        tty.c_lflag = 0;
        tty.c_oflag = 0;
        tty.c_cc[VMIN] = 0;
        tty.c_cc[VTIME] = 5;

        tty.c_iflag &= ~(IXON | IXOFF | IXANY);
        tty.c_cflag |= (CLOCAL | CREAD);
        tty.c_cflag &= ~(PARENB | PARODD);
        
        if (par == 'E') {
            tty.c_cflag |= PARENB;
        } else if (par == 'O') {
            tty.c_cflag |= (PARENB | PARODD);
        }

        tty.c_cflag &= ~CSTOPB;
        tty.c_cflag &= ~CRTSCTS;

        if (tcsetattr(fd, TCSANOW, &tty) != 0) {
            ::close(fd);
            return false;
        }
#endif
        return true;
    }

    void close() {
#ifdef _WIN32
        if (hSerial != INVALID_HANDLE_VALUE) {
            CloseHandle(hSerial);
            hSerial = INVALID_HANDLE_VALUE;
        }
#else
        if (fd >= 0) {
            ::close(fd);
            fd = -1;
        }
#endif
    }

    int write(const uint8_t* data, size_t len) {
#ifdef _WIN32
        DWORD written;
        if (!WriteFile(hSerial, data, len, &written, NULL)) {
            return -1;
        }
        return written;
#else
        return ::write(fd, data, len);
#endif
    }

    int read(uint8_t* buffer, size_t len) {
#ifdef _WIN32
        DWORD read;
        if (!ReadFile(hSerial, buffer, len, &read, NULL)) {
            return -1;
        }
        return read;
#else
        return ::read(fd, buffer, len);
#endif
    }

    void flush() {
#ifdef _WIN32
        PurgeComm(hSerial, PURGE_RXCLEAR | PURGE_TXCLEAR);
#else
        tcflush(fd, TCIOFLUSH);
#endif
    }
};

// Modbus RTU communication class
class ModbusRTU {
private:
    SerialPort* serial;

public:
    ModbusRTU(SerialPort* port) : serial(port) {}

    // Write holding registers (Function Code 0x10)
    bool writeRegisters(uint8_t slaveAddr, uint16_t startAddr, const std::vector<uint16_t>& values) {
        size_t dataLen = values.size() * 2;
        std::vector<uint8_t> frame;
        
        frame.push_back(slaveAddr);           // Slave address
        frame.push_back(0x10);                // Function code: Write Multiple Registers
        frame.push_back(startAddr >> 8);      // Starting address high byte
        frame.push_back(startAddr & 0xFF);    // Starting address low byte
        frame.push_back(values.size() >> 8);  // Number of registers high byte
        frame.push_back(values.size() & 0xFF);// Number of registers low byte
        frame.push_back(dataLen);             // Byte count

        // Add register values
        for (uint16_t val : values) {
            frame.push_back(val >> 8);
            frame.push_back(val & 0xFF);
        }

        // Calculate and append CRC
        uint16_t crc = calculateCRC16(frame.data(), frame.size());
        frame.push_back(crc & 0xFF);
        frame.push_back(crc >> 8);

        serial->flush();
        serial->write(frame.data(), frame.size());

        // Wait for response
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        
        uint8_t response[8];
        int bytesRead = serial->read(response, 8);
        
        return (bytesRead >= 8 && response[0] == slaveAddr && response[1] == 0x10);
    }

    // Read holding registers (Function Code 0x03)
    bool readRegisters(uint8_t slaveAddr, uint16_t startAddr, uint16_t numRegs, std::vector<uint16_t>& values) {
        uint8_t frame[8];
        
        frame[0] = slaveAddr;
        frame[1] = 0x03;
        frame[2] = startAddr >> 8;
        frame[3] = startAddr & 0xFF;
        frame[4] = numRegs >> 8;
        frame[5] = numRegs & 0xFF;

        uint16_t crc = calculateCRC16(frame, 6);
        frame[6] = crc & 0xFF;
        frame[7] = crc >> 8;

        serial->flush();
        serial->write(frame, 8);

        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        
        uint8_t response[256];
        int bytesRead = serial->read(response, 256);
        
        if (bytesRead >= 5 && response[0] == slaveAddr && response[1] == 0x03) {
            uint8_t byteCount = response[2];
            values.clear();
            
            for (int i = 0; i < byteCount / 2; i++) {
                uint16_t val = (response[3 + i * 2] << 8) | response[4 + i * 2];
                values.push_back(val);
            }
            return true;
        }
        
        return false;
    }
};

// LED Display controller
class LEDDisplay {
private:
    ModbusRTU* modbus;
    uint8_t address;

public:
    LEDDisplay(ModbusRTU* mb, uint8_t addr = 1) : modbus(mb), address(addr) {}

    bool displayNumber(int number) {
        // Ensure number is within 3-digit range (-999 to 999)
        if (number < -999) number = -999;
        if (number > 999) number = 999;

        // Convert number to display format
        std::vector<uint16_t> data;
        data.push_back(static_cast<uint16_t>(number));

        return modbus->writeRegisters(address, 0x1000, data);
    }

    bool testConnection() {
        std::vector<uint16_t> values;
        return modbus->readRegisters(address, 0x1000, 1, values);
    }
};

#endif // MODBUS_COMMON_H