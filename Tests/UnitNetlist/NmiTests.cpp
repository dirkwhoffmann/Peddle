// -----------------------------------------------------------------------------
// This file is part of Peddle - A MOS 65xx CPU emulator
//
// Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
// Published under the terms of the MIT License
// -----------------------------------------------------------------------------

// Deterministic NMI tests: Peddle vs. perfect6502 (transistor-level simulation
// of the NMOS 6502). Sweeps NMI pulses of different lengths across IRQ and BRK
// sequences, across another NMI sequence, and holds the NMI line low across
// later IRQs. Every bus address is compared.
//
// Each scenario runs in two variants:
//
//   between:  Peddle's lines change between two cycles, like the netlist pins.
//   phase1:   Peddle's lines change in the first clock phase of the previous
//             cycle (see Peddle::phi1()). This is how VirtualC64
//             drives the lines. Both variants must produce the same bus trace.
//
// NOTE: The executable links the perfect6502 netlist, which is licensed under
// CC BY-NC-SA 3.0 (see Tests/README.md). This file itself is MIT licensed.

#include "doctest.h"
#include "Peddle.h"
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

extern "C" {
void *initAndResetChip(void);
void destroyChip(void *state);
void step(void *state);
unsigned short readAddressBus(void *state);
void setNode(void *state, unsigned short nn, unsigned char s);
void recalcNodeList(void *state);
extern unsigned char memory[65536];
}

using namespace peddle;

static constexpr unsigned short NODE_IRQ = 103;
static constexpr unsigned short NODE_NMI = 1297;

// Number of compared cycles per scenario
static constexpr int CYCLES = 130;

// A line change: in cycle 'cycle', the line goes low (value 0) or high (1)
struct Event { int cycle; bool nmi; bool value; };

struct CPU : Peddle {

    u8 ram[65536];
    u16 last = 0;

    u8 read(u16 addr) override { last = addr; return ram[addr]; }
    void write(u16 addr, u8 val) override { last = addr; ram[addr] = val; }
    u8 readDasm(u16 addr) const override { return ram[addr]; }

    // Emulates the first clock phase of the current cycle (if set)
    std::function<void()> onPhi1;
    void phi1() override { if (onPhi1) onPhi1(); }
};

/* Memory layout
 *
 *   $0300  CLI, followed by NOPs (BRK at $0310 in BRK scenarios)
 *   $0400  NMI handler: RTI
 *   $0500  IRQ and BRK handler: RTI
 */
static void setupMemory(u8 *mem, bool brk)
{
    memset(mem, 0xEA, 65536);
    mem[0xFFFC] = 0x00; mem[0xFFFD] = 0x03;
    mem[0xFFFA] = 0x00; mem[0xFFFB] = 0x04;
    mem[0xFFFE] = 0x00; mem[0xFFFF] = 0x05;
    mem[0x0300] = 0x58;
    if (brk) mem[0x0310] = 0x00;
    mem[0x0400] = 0x40;
    mem[0x0500] = 0x40;
}

static bool isVectorRead(u16 addr)
{
    return addr == 0xFFFF || addr == 0xFFFC || addr == 0xFFFD;
}

/* Runs a scenario. In the 'between' variant, the event list is adjusted on the
 * fly: an NMI release right after a vector read is delayed by one cycle (see
 * the known differences in Tests/README.md). The adjusted list is returned in
 * 'events' and replayed unchanged in the 'phase1' variant.
 */
static std::string run(std::vector<Event> &events, bool brk, bool phase1, std::string &netTrace)
{
    void *chip;
    CPU cpu;

    setupMemory(memory, brk);
    setupMemory(cpu.ram, brk);
    chip = initAndResetChip();

    cpu.setModel(CPUModel::MOS_6502);
    cpu.hardReset();
    cpu.setSP(0xC0); // The netlist's power-up value

    auto netCycle = [&]() { step(chip); step(chip); return readAddressBus(chip); };
    auto netPin = [&](bool nmi, bool value) {
        setNode(chip, nmi ? NODE_NMI : NODE_IRQ, value); recalcNodeList(chip);
    };
    auto cpuPin = [&](bool nmi, bool value) {
        if (nmi) value ? cpu.releaseNmiLine(1) : cpu.pullDownNmiLine(1);
        else value ? cpu.releaseIrqLine(1) : cpu.pullDownIrqLine(1);
    };

    // Run both CPUs up to the first instruction (CLI at $0300)
    while (netCycle() != 0x0300) { }
    do { cpu.executeCycle(); } while (cpu.last != 0x0300);

    std::string net, ped;
    std::vector<Event> adjusted;
    u16 lastPeddle = 0;

    // In the phase1 variant, events of the first cycle are applied up front
    if (phase1) for (auto &e : events) if (e.cycle == 1) cpuPin(e.nmi, e.value);

    for (int c = 1; c <= CYCLES; c++) {

        // Collect the events of this cycle
        for (auto &e : events) {

            if (e.cycle != c) continue;

            Event f = e;
            if (!phase1 && f.nmi && f.value && isVectorRead(lastPeddle)) {

                // Known difference: keep the line low for one more cycle
                f.cycle++;
                for (auto &g : events) if (&g != &e && g.nmi && g.cycle == f.cycle) g.cycle++;
                e = f;
                continue;
            }
            netPin(f.nmi, f.value);
            if (!phase1) cpuPin(f.nmi, f.value);
            adjusted.push_back(f);
        }

        char buf[8];
        snprintf(buf, sizeof(buf), "%04X ", netCycle()); net += buf;

        if (phase1) {

            // Apply the events of the next cycle in the first clock phase
            cpu.onPhi1 = [&]() {
                for (auto &e : events) if (e.cycle == c + 1) cpuPin(e.nmi, e.value);
            };
            cpu.executeCycle();
            cpu.onPhi1 = nullptr;

        } else {

            cpu.executeCycle();
        }

        lastPeddle = cpu.last;
        snprintf(buf, sizeof(buf), "%04X ", cpu.last); ped += buf;
    }

    destroyChip(chip);
    if (!phase1) events = adjusted;
    netTrace = net;
    return ped;
}

namespace {

struct Scenario { bool brk; std::vector<Event> events; };

std::string describe(const std::vector<Event> &events)
{
    std::string result;
    for (auto &e : events) {
        result += " " + std::to_string(e.cycle) + ":" + (e.nmi ? "NMI" : "IRQ") + (e.value ? "^" : "v");
    }
    return result;
}

// Runs all scenarios in both variants. Reports the first three differences.
void check(const std::vector<Scenario> &scenarios)
{
    int failures = 0;

    for (auto &sc : scenarios) {

        // The phase1 variant replays the event list adjusted by the first run
        auto events = sc.events;

        for (bool phase1 : { false, true }) {

            std::string net;
            auto ped = run(events, sc.brk, phase1, net);
            if (ped == net) continue;

            if (++failures <= 3) {

                FAIL_CHECK("Scenario differs (" << std::string(phase1 ? "phase1" : "between")
                           << " variant). Events:" << describe(events)
                           << "\n  net    " << net.substr(0, 300)
                           << "\n  peddle " << ped.substr(0, 300));
            }
            break;
        }
    }

    MESSAGE(scenarios.size() << " scenarios, " << failures << " differ");
    CHECK(failures == 0);
}

// NMI pulses of 1, 2 and 4 cycles, and a line held low (0), starting in cycle s
std::vector<std::vector<Event>> nmiPulses(int first = 1)
{
    std::vector<std::vector<Event>> result;

    for (int len : { 1, 2, 4, 0 }) {

        for (int s = first; s <= 40; s++) {

            std::vector<Event> nmi = { { s, true, false } };
            if (len) nmi.push_back({ s + len, true, true });
            result.push_back(nmi);
        }
    }
    return result;
}

}

TEST_SUITE("NMI") {

TEST_CASE("NMI pulses across an IRQ sequence")
{
    // IRQ pulse in cycles 10 to 15
    std::vector<Scenario> scenarios;

    for (auto events : nmiPulses()) {

        events.push_back({ 10, false, false });
        events.push_back({ 16, false, true });
        scenarios.push_back({ false, events });
    }
    check(scenarios);
}

TEST_CASE("NMI pulses across a BRK sequence")
{
    // BRK at $0310
    std::vector<Scenario> scenarios;

    for (auto &events : nmiPulses()) scenarios.push_back({ true, events });
    check(scenarios);
}

TEST_CASE("NMI pulses across another NMI sequence")
{
    // First NMI pulse in cycles 5 and 6
    std::vector<Scenario> scenarios;

    for (auto events : nmiPulses(8)) {

        events.push_back({ 5, true, false });
        events.push_back({ 7, true, true });
        scenarios.push_back({ false, events });
    }
    check(scenarios);
}

TEST_CASE("An NMI line held low doesn't trigger again after IRQs")
{
    std::vector<Scenario> scenarios;

    for (int k = 0; k < 40; k++) {

        scenarios.push_back({ false, {
            { 4, true, false }, { 4 + k, false, false }, { 10 + k, false, true } } });
    }
    check(scenarios);
}

}
