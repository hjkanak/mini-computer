// Fixed parameters of the simulated machine and of the operating system.

#ifndef CONFIG_HPP
#define CONFIG_HPP

#include <cstdint>

constexpr int NUM_PROCESSORS = 4;
constexpr int TIME_SLICE = 10;          // instructions a process runs per turn
constexpr int SLICE_SLEEP_US = 10;      // pause after every time slice
constexpr int IDLE_SLEEP_US = 1000;     // pause when there is nothing to run

constexpr uint32_t PAGE_SIZE = 512;
constexpr uint32_t PHYSICAL_MEMORY_SIZE = 8192;
constexpr uint32_t NUM_FRAMES = PHYSICAL_MEMORY_SIZE / PAGE_SIZE;
constexpr uint32_t RESERVED_FRAME = 0;  // never handed out

constexpr uint32_t INSTRUCTION_SPACE_SIZE = 1024;
constexpr uint32_t DATA_SPACE_SIZE = 4096;
constexpr uint32_t NUM_INSTRUCTION_PAGES = INSTRUCTION_SPACE_SIZE / PAGE_SIZE;
constexpr uint32_t NUM_DATA_PAGES = DATA_SPACE_SIZE / PAGE_SIZE;
constexpr uint32_t NUM_LOGICAL_PAGES = NUM_INSTRUCTION_PAGES + NUM_DATA_PAGES;

static_assert(PHYSICAL_MEMORY_SIZE % PAGE_SIZE == 0, "memory must be whole pages");
static_assert(INSTRUCTION_SPACE_SIZE % PAGE_SIZE == 0, "instruction space must be whole pages");
static_assert(DATA_SPACE_SIZE % PAGE_SIZE == 0, "data space must be whole pages");
static_assert(PAGE_SIZE % 4 == 0, "pages must hold whole words");

constexpr const char* PROGRAM_BYTE_FILE = "program.byte";
constexpr const char* LOG_FILE = "simulation.log";

#endif
