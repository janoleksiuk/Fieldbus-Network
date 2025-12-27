// counter.cpp - LED Display Counter Application
// Implements up/down counter with 0.5s refresh rate

#include "header/modbus_common.h"
#include <thread>
#include <chrono>
#include <atomic>
#include <csignal>

// Global variable for signal handling
std::atomic<bool> g_running(true);

// Signal handler for Ctrl+C
void signalHandler(int signal) {
    if (signal == SIGINT) {
        std::cout << "\n\nStopping counter..." << std::endl;
        g_running = false;
    }
}

// Counter Application class
class CounterApplication {
private:
    SerialPort serial;
    ModbusRTU modbus;
    LEDDisplay display;
    int currentValue;
    bool countingUp;

public:
    CounterApplication(const std::string& portName) 
        : serial(portName), modbus(&serial), display(&modbus), 
          currentValue(0), countingUp(true) {}

    bool initialize(int baudRate = 9600, char parity = 'N', uint8_t deviceAddr = 1) {
        std::cout << "Opening serial port..." << std::endl;
        
        if (!serial.open(baudRate, parity)) {
            std::cout << "ERROR: Failed to open serial port!" << std::endl;
            return false;
        }

        std::cout << "Testing connection to LED display..." << std::endl;
        
        if (!display.testConnection()) {
            std::cout << "Warning: Could not verify connection to display" << std::endl;
            std::cout << "Continuing anyway..." << std::endl;
        } else {
            std::cout << "✓ Display connected successfully!" << std::endl;
        }

        return true;
    }

    void runCounter(int start, int end, bool up) {
        currentValue = start;
        countingUp = up;

        std::cout << "\n=== Counter Started ===" << std::endl;
        std::cout << "Mode: " << (countingUp ? "Counting UP" : "Counting DOWN") << std::endl;
        std::cout << "Range: " << start << " to " << end << std::endl;
        std::cout << "Update rate: 0.5 seconds" << std::endl;
        std::cout << "Press Ctrl+C to stop\n" << std::endl;

        while (g_running) {
            // Display current value
            if (display.displayNumber(currentValue)) {
                std::cout << "Display: " << currentValue << std::endl;
            } else {
                std::cout << "Warning: Failed to update display (value: " 
                         << currentValue << ")" << std::endl;
            }

            // Wait 0.5 seconds (500ms as per specification)
            std::this_thread::sleep_for(std::chrono::milliseconds(500));

            // Update counter value
            if (countingUp) {
                currentValue++;
                if (currentValue > end) {
                    currentValue = start;
                }
            } else {
                currentValue--;
                if (currentValue < end) {
                    currentValue = start;
                }
            }
        }

        std::cout << "\nCounter stopped." << std::endl;
    }

    void displayStaticNumber(int number) {
        std::cout << "Displaying static number: " << number << std::endl;
        if (display.displayNumber(number)) {
            std::cout << "✓ Number displayed successfully" << std::endl;
        } else {
            std::cout << "ERROR: Failed to display number" << std::endl;
        }
    }
};

// Print usage information
void printUsage(const char* programName) {
    std::cout << "\n=== LED Display Counter Application ===" << std::endl;
    std::cout << "\nUsage:" << std::endl;
    std::cout << "  " << programName << " <port> [mode] [start] [end]" << std::endl;
    std::cout << "\nParameters:" << std::endl;
    std::cout << "  port  - Serial port (e.g., COM3 or /dev/ttyUSB0)" << std::endl;
    std::cout << "  mode  - up, down, or static (default: up)" << std::endl;
    std::cout << "  start - Starting value (default: 0 for up, 999 for down)" << std::endl;
    std::cout << "  end   - Ending value (default: 999 for up, 0 for down)" << std::endl;
    std::cout << "\nExamples:" << std::endl;
    std::cout << "  " << programName << " COM3" << std::endl;
    std::cout << "  " << programName << " COM3 up" << std::endl;
    std::cout << "  " << programName << " COM3 down" << std::endl;
    std::cout << "  " << programName << " COM3 up 0 100" << std::endl;
    std::cout << "  " << programName << " /dev/ttyUSB0 down 500 0" << std::endl;
    std::cout << "  " << programName << " COM3 static 123" << std::endl;
    std::cout << std::endl;
}

// Main function
int main(int argc, char* argv[]) {
    // Default values
    std::string portName;
    std::string mode = "up";
    int start = 0;
    int end = 999;

    // Parse command line arguments
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }

    portName = argv[1];

    if (argc >= 3) {
        mode = argv[2];
        
        // Convert mode to lowercase
        for (char& c : mode) {
            c = tolower(c);
        }
    }

    // Set default values based on mode
    if (mode == "down") {
        start = 999;
        end = 0;
    } else if (mode == "static") {
        if (argc < 4) {
            std::cout << "ERROR: Static mode requires a value" << std::endl;
            printUsage(argv[0]);
            return 1;
        }
    }

    // Override with user-specified values
    if (argc >= 4 && mode != "static") {
        start = atoi(argv[3]);
    }
    
    if (argc >= 5) {
        end = atoi(argv[4]);
    }

    // Register signal handler for Ctrl+C
    signal(SIGINT, signalHandler);

    // Create and initialize application
    CounterApplication app(portName);

    std::cout << "=== LED Display Counter Application ===" << std::endl;
    std::cout << "Serial port: " << portName << std::endl;
    std::cout << "Baud rate: 9600" << std::endl;
    std::cout << "Parity: None" << std::endl;
    std::cout << "Device address: 1" << std::endl;
    std::cout << std::endl;

    if (!app.initialize(9600, 'N', 1)) {
        std::cout << "Failed to initialize application!" << std::endl;
        return 1;
    }

    // Run the application based on mode
    if (mode == "static") {
        int value = atoi(argv[3]);
        app.displayStaticNumber(value);
    } else if (mode == "up") {
        app.runCounter(start, end, true);
    } else if (mode == "down") {
        app.runCounter(start, end, false);
    } else {
        std::cout << "ERROR: Invalid mode '" << mode << "'" << std::endl;
        std::cout << "Valid modes: up, down, static" << std::endl;
        return 1;
    }

    std::cout << "\nApplication terminated." << std::endl;
    return 0;
}