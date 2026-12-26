#include <chrono>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <random>
#include <string>
#include <thread>

#include <sys/select.h>
#include <termios.h>
#include <unistd.h>

#include "pico_emulator.hpp"
#include "gpio_emulator.hpp"
#include "board_model.hpp"

int firmware_main();

uint8_t emulated_flash[PICO_FLASH_SIZE_BYTES];

namespace {
    constexpr int QUIT_KEY = 29; // Ctrl-]

    const auto start_time = std::chrono::steady_clock::now();
    char** arguments = nullptr;
    std::string flash_filename;
    std::atomic<uint32_t> gpio = 0;
    std::mutex gpio_mutex;
    termios original_termios;
    volatile sig_atomic_t terminal_changed = 0;

    BoardModel& board_model()
    {
        static BoardModel the_model;
        return the_model;
    }

    void restore_terminal()
    {
        if(terminal_changed) {
            terminal_changed = 0;
            // Normal text, show cursor, and move to the bottom of the screen
            static const char reset[] = "\033[0m\033[?25h\033[999;1H\n";
            if(write(STDOUT_FILENO, reset, sizeof(reset)-1)) { }
            tcsetattr(STDIN_FILENO, TCSANOW, &original_termios);
        }
    }

    void quit_on_signal(int)
    {
        restore_terminal();
        _exit(1);
    }

    void load_flash()
    {
        memset(emulated_flash, 0xFF, sizeof(emulated_flash));
        if(FILE* file = fopen(flash_filename.c_str(), "rb")) {
            size_t size = fread(emulated_flash, 1, sizeof(emulated_flash), file);
            fclose(file);
            if(size != sizeof(emulated_flash)) {
                memset(emulated_flash, 0xFF, sizeof(emulated_flash));
            }
        }
    }

    void save_flash()
    {
        if(FILE* file = fopen(flash_filename.c_str(), "wb")) {
            fwrite(emulated_flash, 1, sizeof(emulated_flash), file);
            fclose(file);
        }
    }
}

absolute_time_t get_absolute_time()
{
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now() - start_time).count();
}

void sleep_us(uint64_t us)
{
    if(us >= 1000) {
        fflush(stdout);
        std::this_thread::sleep_for(std::chrono::microseconds(us));
    } else {
        uint64_t end = get_absolute_time() + us;
        while(get_absolute_time() < end) { }
    }
}

void stdio_init_all()
{
    if(tcgetattr(STDIN_FILENO, &original_termios) != 0) {
        fprintf(stderr, "The emulator must be run in a terminal\n");
        exit(1);
    }
    atexit(restore_terminal);
    signal(SIGTERM, quit_on_signal);
    signal(SIGHUP, quit_on_signal);

    // Pass all keys, including Ctrl-c etc, to the firmware
    termios raw = original_termios;
    raw.c_iflag &= ~(BRKINT | ICRNL | INLCR | IGNCR | ISTRIP | IXON);
    raw.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    terminal_changed = 1;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    printf("\033[2J");
}

int putchar_raw(int c)
{
    return putchar(c);
}

int getchar_timeout_us(uint32_t us)
{
    fflush(stdout);
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(STDIN_FILENO, &fds);
    timeval timeout;
    timeout.tv_sec = us/1000000;
    timeout.tv_usec = us%1000000;
    if(select(STDIN_FILENO+1, &fds, nullptr, nullptr, &timeout) <= 0) {
        return -1;
    }
    unsigned char c;
    if(read(STDIN_FILENO, &c, 1) != 1 or c == QUIT_KEY) {
        // Do not use exit() as the thread for core 1 may still be running
        restore_terminal();
        _exit(0);
    }
    return c;
}

uint32_t gpio_get_all()
{
    return gpio;
}

void gpio_put_masked(uint32_t mask, uint32_t value)
{
    gpio_put_at_time(mask, value, get_absolute_time()*1e-6);
}

void gpio_put_at_time(uint32_t mask, uint32_t value, double time)
{
    std::lock_guard<std::mutex> lock(gpio_mutex);
    gpio = (gpio & ~mask) | (value & mask);
    board_model().update(gpio, time);
}

void multicore_launch_core1(void (*entry)())
{
    std::thread(entry).detach();
}

uint32_t get_rand_32()
{
    static std::random_device the_device;
    return the_device();
}

void flash_range_erase(uint32_t offset, size_t size)
{
    memset(emulated_flash + offset, 0xFF, size);
    save_flash();
}

void flash_range_program(uint32_t offset, const uint8_t* data, size_t size)
{
    // As in real flash, programming can only clear bits
    for(size_t i=0; i<size; ++i) {
        emulated_flash[offset + i] &= data[i];
    }
    save_flash();
}

void watchdog_enable(uint32_t, bool)
{
    // Start the program again, as a reboot would
    fflush(stdout);
    restore_terminal();
    execvp(arguments[0], arguments);
    perror("Could not restart emulator");
    exit(1);
}

int main(int argc, char** argv)
{
    if(argc > 1) {
        printf("Usage: %s\n\n"
            "Run the flasher firmware in this terminal. Press Ctrl-] to quit.\n\n"
            "Files, in the same directory as the program:\n"
            "  flasher_emulator.log   : what the board would do (new for each run)\n"
            "  flasher_emulator.flash : contents of the flash, i.e. saved settings\n", argv[0]);
        return 0;
    }
    arguments = argv;
    flash_filename = std::string(argv[0]) + ".flash";
    load_flash();
    FILE* log = fopen((std::string(argv[0]) + ".log").c_str(), "w");
    board_model().set_log(log);
    return firmware_main();
}
