// sniffer.cpp - Network Scanner for Modbus RTU devices
// Automatically detects: addresses, baud rates, parity bits, and supported functions

#include "header/modbus_common.h"
#include <thread>
#include <chrono>
#include <iomanip>

// Device information structure
struct DeviceInfo {
    uint8_t address;
    int baudRate;
    char parity;
    std::vector<uint8_t> supportedFunctions;
    
    void print() const {
        std::cout << "\n╔═══════════════════════════════════════╗" << std::endl;
        std::cout << "║        DEVICE DETECTED                ║" << std::endl;
        std::cout << "╠═══════════════════════════════════════╣" << std::endl;
        std::cout << "║ Address:    " << std::setw(3) << (int)address 
                  << "                       ║" << std::endl;
        std::cout << "║ Baud Rate:  " << std::setw(6) << baudRate 
                  << " bps                ║" << std::endl;
        std::cout << "║ Parity:     " << parity 
                  << "                         ║" << std::endl;
        std::cout << "║ Functions:  ";
        
        if (supportedFunctions.empty()) {
            std::cout << "Unknown               ║" << std::endl;
        } else {
            for (size_t i = 0; i < supportedFunctions.size(); i++) {
                if (i == 0) {
                    std::cout << "0x" << std::hex << std::setfill('0') << std::setw(2) 
                             << (int)supportedFunctions[i] << std::dec << std::setfill(' ');
                    if (supportedFunctions.size() == 1) {
                        std::cout << "                  ║" << std::endl;
                    } else {
                        std::cout << "               ║" << std::endl;
                    }
                } else {
                    std::cout << "║             0x" << std::hex << std::setfill('0') 
                             << std::setw(2) << (int)supportedFunctions[i] 
                             << std::dec << std::setfill(' ') << "               ║" << std::endl;
                }
            }
        }
        std::cout << "╚═══════════════════════════════════════╝" << std::endl;
    }
};

// Network Scanner class
class NetworkScanner {
private:
    SerialPort* serial;
    std::vector<DeviceInfo> foundDevices;
    
    // Configuration
    int addressRangeStart;
    int addressRangeEnd;
    bool quickScan;
    bool verbose;

public:
    NetworkScanner(SerialPort* port, bool quick = false, bool verb = true) 
        : serial(port), addressRangeStart(1), addressRangeEnd(247), 
          quickScan(quick), verbose(verb) {}

    void setAddressRange(int start, int end) {
        addressRangeStart = start;
        addressRangeEnd = end;
    }

    std::vector<DeviceInfo> scan() {
        foundDevices.clear();
        
        std::cout << "\n╔═══════════════════════════════════════════════╗" << std::endl;
        std::cout << "║     MODBUS RTU NETWORK SCANNER                ║" << std::endl;
        std::cout << "╠═══════════════════════════════════════════════╣" << std::endl;
        std::cout << "║ Address range: " << std::setw(3) << addressRangeStart 
                  << " - " << std::setw(3) << addressRangeEnd << "                    ║" << std::endl;
        std::cout << "║ Scan mode:     " << (quickScan ? "Quick (9600 only)" : "Full           ") 
                  << "       ║" << std::endl;
        std::cout << "╚═══════════════════════════════════════════════╝\n" << std::endl;

        // Test different baud rates
        std::vector<int> baudRates;
        if (quickScan) {
            baudRates = {9600}; // Quick scan: only most common baud rate
        } else {
            baudRates = {9600, 19200, 4800, 38400, 57600, 115200}; // Full scan
        }
        
        std::vector<char> parities = {'N', 'E', 'O'};

        int totalTests = baudRates.size() * parities.size() * 
                        (addressRangeEnd - addressRangeStart + 1);
        int currentTest = 0;

        for (int baud : baudRates) {
            for (char par : parities) {
                if (verbose) {
                    std::cout << "\n[Scanning] Baud: " << baud << " bps, Parity: " 
                             << par << std::endl;
                }
                
                serial->close();
                if (!serial->open(baud, par)) {
                    std::cout << "  ⚠ Failed to open port with these settings" << std::endl;
                    continue;
                }

                // Small delay to stabilize connection
                std::this_thread::sleep_for(std::chrono::milliseconds(100));

                // Test addresses
                for (int addr = addressRangeStart; addr <= addressRangeEnd; addr++) {
                    currentTest++;
                    
                    // Progress indicator
                    if (verbose && addr % 25 == 0) {
                        int progress = (currentTest * 100) / totalTests;
                        std::cout << "  Progress: " << progress << "% (Address " 
                                 << addr << ")" << std::endl;
                    }

                    ModbusRTU modbus(serial);
                    
                    // Try to communicate with device
                    if (testDevice(addr, &modbus)) {
                        // Device found! Collect information
                        DeviceInfo dev;
                        dev.address = addr;
                        dev.baudRate = baud;
                        dev.parity = par;
                        
                        // Test supported functions
                        dev.supportedFunctions = detectFunctions(addr, &modbus);
                        
                        foundDevices.push_back(dev);
                        dev.print();
                        
                        // In quick scan, stop after first device
                        if (quickScan) {
                            std::cout << "\n✓ Device found in quick scan mode. Stopping." << std::endl;
                            return foundDevices;
                        }
                    }
                }
            }
        }

        return foundDevices;
    }

    void printSummary() {
        std::cout << "\n╔═══════════════════════════════════════════════╗" << std::endl;
        std::cout << "║           SCAN COMPLETE                       ║" << std::endl;
        std::cout << "╠═══════════════════════════════════════════════╣" << std::endl;
        std::cout << "║ Total devices found: " << std::setw(2) << foundDevices.size() 
                  << "                       ║" << std::endl;
        std::cout << "╚═══════════════════════════════════════════════╝\n" << std::endl;

        if (foundDevices.empty()) {
            std::cout << "No devices detected on the network." << std::endl;
            std::cout << "\nTroubleshooting tips:" << std::endl;
            std::cout << "  • Check physical connections (RS-485 A, B terminals)" << std::endl;
            std::cout << "  • Verify 24V power supply is connected" << std::endl;
            std::cout << "  • Ensure correct COM port is selected" << std::endl;
            std::cout << "  • Try increasing address range" << std::endl;
            std::cout << "  • Check device documentation for default settings" << std::endl;
        } else {
            std::cout << "Devices summary:" << std::endl;
            for (const auto& dev : foundDevices) {
                std::cout << "  • Address " << (int)dev.address 
                         << " @ " << dev.baudRate << " bps, Parity: " << dev.parity 
                         << std::endl;
            }
        }
    }

private:
    bool testDevice(uint8_t addr, ModbusRTU* modbus) {
        std::vector<uint16_t> values;
        
        // Try reading holding registers (most common function)
        if (modbus->readRegisters(addr, 0x1000, 1, values)) {
            return true;
        }
        
        // Try alternative starting addresses
        if (modbus->readRegisters(addr, 0x0000, 1, values)) {
            return true;
        }
        
        return false;
    }

    std::vector<uint8_t> detectFunctions(uint8_t addr, ModbusRTU* modbus) {
        std::vector<uint8_t> supported;
        
        // Test common Modbus functions
        struct FunctionTest {
            uint8_t code;
            const char* name;
        };
        
        FunctionTest tests[] = {
            {0x03, "Read Holding Registers"},
            {0x04, "Read Input Registers"},
            {0x06, "Write Single Register"},
            {0x10, "Write Multiple Registers"}
        };

        for (const auto& test : tests) {
            if (testFunction(addr, test.code, modbus)) {
                supported.push_back(test.code);
                if (verbose) {
                    std::cout << "    ✓ Function 0x" << std::hex << (int)test.code 
                             << std::dec << " (" << test.name << ")" << std::endl;
                }
            }
        }

        return supported;
    }

    bool testFunction(uint8_t addr, uint8_t funcCode, ModbusRTU* modbus) {
        std::vector<uint16_t> values;
        
        switch(funcCode) {
            case 0x03: // Read Holding Registers
            case 0x04: // Read Input Registers
                return modbus->readRegisters(addr, 0x1000, 1, values);
                
            case 0x06: // Write Single Register
            case 0x10: // Write Multiple Registers
                // Test write by writing 0 (safe operation)
                return modbus->writeRegisters(addr, 0x1000, {0});
        }
        
        return false;
    }
};

// Print usage information
void printUsage(const char* programName) {
    std::cout << "\n=== Modbus RTU Network Sniffer ===" << std::endl;
    std::cout << "\nUsage:" << std::endl;
    std::cout << "  " << programName << " <port> [options]" << std::endl;
    std::cout << "\nParameters:" << std::endl;
    std::cout << "  port       - Serial port (e.g., COM3 or /dev/ttyUSB0)" << std::endl;
    std::cout << "\nOptions:" << std::endl;
    std::cout << "  -q         - Quick scan (9600 baud only, stops at first device)" << std::endl;
    std::cout << "  -s <start> - Start address (default: 1)" << std::endl;
    std::cout << "  -e <end>   - End address (default: 247)" << std::endl;
    std::cout << "  -v         - Verbose output (default: on)" << std::endl;
    std::cout << "\nExamples:" << std::endl;
    std::cout << "  " << programName << " COM3" << std::endl;
    std::cout << "  " << programName << " COM3 -q" << std::endl;
    std::cout << "  " << programName << " COM3 -s 1 -e 10" << std::endl;
    std::cout << "  " << programName << " /dev/ttyUSB0 -q" << std::endl;
    std::cout << std::endl;
}

// Main function
int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }

    std::string portName = argv[1];
    bool quickScan = false;
    bool verbose = true;
    int startAddr = 1;
    int endAddr = 247;

    // Parse command line arguments
    for (int i = 2; i < argc; i++) {
        std::string arg = argv[i];
        
        if (arg == "-q") {
            quickScan = true;
        } else if (arg == "-v") {
            verbose = true;
        } else if (arg == "-s" && i + 1 < argc) {
            startAddr = atoi(argv[++i]);
        } else if (arg == "-e" && i + 1 < argc) {
            endAddr = atoi(argv[++i]);
        }
    }

    // Validate address range
    if (startAddr < 1 || startAddr > 247 || endAddr < 1 || endAddr > 247 || startAddr > endAddr) {
        std::cout << "ERROR: Invalid address range. Must be between 1-247." << std::endl;
        return 1;
    }

    // Create scanner
    SerialPort serial(portName);
    NetworkScanner scanner(&serial, quickScan, verbose);
    scanner.setAddressRange(startAddr, endAddr);

    // Run scan
    auto startTime = std::chrono::steady_clock::now();
    scanner.scan();
    auto endTime = std::chrono::steady_clock::now();
    
    auto duration = std::chrono::duration_cast<std::chrono::seconds>(endTime - startTime);

    // Print summary
    scanner.printSummary();
    std::cout << "\nScan completed in " << duration.count() << " seconds." << std::endl;

    return 0;
}