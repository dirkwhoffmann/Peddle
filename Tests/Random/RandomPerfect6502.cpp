// -----------------------------------------------------------------------------
// This file is part of Peddle - A MOS 65xx CPU emulator
//
// Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
// Published under the terms of the MIT License
// -----------------------------------------------------------------------------

// Randomized test: Peddle vs. perfect6502 (transistor-level simulation of the
// NMOS 6502). Runs random programs on both CPUs in lockstep and compares every
// bus cycle (address, direction, data, SYNC) and, at each instruction
// boundary, the registers.
//
// The test is compiled with PEDDLE_EMULATE_JAM enabled. When a program reaches
// a JAM opcode, the halt state is compared for a number of cycles. Afterwards,
// the RES line is pulsed, and the program continues after a soft reset.
//
// NOTE: The executable links the perfect6502 netlist, which is licensed under
// CC BY-NC-SA 3.0 (see Tests/README.md). This file itself is MIT licensed.

#include "Peddle.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>
#include <map>
#include <array>
#include <cstdarg>
#include <ctime>
#include <functional>

extern "C" {
void *initAndResetChip(void);
void destroyChip(void *state);
void step(void *state);
unsigned short readPC(void *state);
unsigned char readA(void *state);
unsigned char readX(void *state);
unsigned char readY(void *state);
unsigned char readSP(void *state);
unsigned char readP(void *state);
unsigned char readRW(void *state);
unsigned short readAddressBus(void *state);
unsigned char readDataBus(void *state);
void setNode(void *state, unsigned short nn, unsigned char s);
unsigned char isNodeHigh(void *state, unsigned short nn);
void recalcNodeList(void *state);
extern unsigned char memory[65536];
}

using namespace peddle;

// Node numbers from netlist_6502.h
static constexpr unsigned short NODE_IRQ  = 103;
static constexpr unsigned short NODE_NMI  = 1297;
static constexpr unsigned short NODE_SYNC = 539;
static constexpr unsigned short NODE_RES  = 159;
static constexpr unsigned short NODE_RDY  = 89;

struct Cycle {

    u16 addr = 0;
    u8 data = 0;
    bool write = false;
    bool sync = false;
};

static std::string str(const Cycle &c)
{
    char buf[64];
    snprintf(buf, sizeof(buf), "%s %04X %02X%s", c.write ? "W" : "R", c.addr, c.data, c.sync ? " SYNC" : "");
    return buf;
}

//
// Peddle side
//

class TestCPU : public Peddle {

public:

    u8 ram[65536] = { };
    std::vector<Cycle> log;
    bool jammed = false;

    u8 read(u16 addr) override { log.push_back({ addr, ram[addr], false }); return ram[addr]; }
    void write(u16 addr, u8 val) override { ram[addr] = val; log.push_back({ addr, val, true }); }
    u8 readDasm(u16 addr) const override { return ram[addr]; }
    void didHaltCPU() override { jammed = true; }

    // Emulates the first clock phase of the current cycle (if set)
    std::function<void()> onPhi1;
    void phi1() override { if (onPhi1) onPhi1(); }

    bool atFetch() const { return inFetchPhase(); }
};

//
// Netlist side
//

struct Netlist {

    void *state = nullptr;

    void init() { state = initAndResetChip(); }
    void destroy() { if (state) destroyChip(state); state = nullptr; }

    // Executes one full clock cycle (phi1, then phi2 with the memory access)
    Cycle cycle() {

        Cycle c;
        step(state);                        // phi1
        c.sync = isNodeHigh(state, NODE_SYNC);
        step(state);                        // phi2 (memory access)
        c.addr = readAddressBus(state);
        c.write = !readRW(state);
        c.data = memory[c.addr];
        return c;
    }

    void setPin(unsigned short node, bool high) { setNode(state, node, high); recalcNodeList(state); }
};

//
// Test driver
//

struct Options {

    u64 seed = 1;
    int programs = 100;
    int instructions = 1000;
    bool contention = false;    // Include the opcodes perfect6502 gets wrong
    bool irq = false;           // Random IRQ pulses
    bool nmi = false;           // Random NMI pulses
    bool jam = false;           // Include JAM opcodes in the random memory
    bool rdy = false;           // Pull down the RDY line at random times
    int verbose = 0;
};

// Number of cycles compared after a program has reached a JAM opcode
static constexpr int JAM_CYCLES = 24;

//
// Console output (same layout as the test applications of Moira)
//

static void printBanner(const char *description)
{
    printf("Peddle - A MOS Technology 65xx CPU emulator\n\n");
    printf("Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de\n");
    printf("Published under the terms of the MIT License\n\n");
    printf("%s\n", description);
}

static void printSetting(const char *key, const char *fmt, ...)
{
    printf("%15s : ", key);

    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);

    printf("\n");
}

/* Prints the progress of the test as a row of dots. A progress of 100%
 * corresponds to 32 dots.
 */
class Progress {

public:

    static constexpr int dots = 32;

    // Reports the current progress (0 ... 100)
    void update(double percent)
    {
        int needed = int(percent * dots / 100.0);
        if (needed > dots) needed = dots;
        if (needed <= printed) return;

        while (printed < needed) { putchar('.'); printed++; }
        fflush(stdout);
    }

    // Completes the row
    void finish() { update(100.0); }

private:

    int printed = 0;
};

/* Undocumented opcodes whose result stems from bus contention on the real
 * chip. perfect6502 does not reproduce the contention (e.g., ALR acts like
 * LSR A), so it can't serve as a reference for them.
 */
static bool isContention(u8 op)
{
    switch (op) {
        case 0x0B: case 0x2B: case 0x4B: case 0x6B: case 0x8B: case 0xAB: case 0xCB:
        case 0xBB:
            return true;
        default:
            return false;
    }
}

static bool isJam(u8 op)
{
    return (op & 0x0F) == 0x02 && op != 0x82 && op != 0xA2 && op != 0xC2 && op != 0xE2;
}

struct Stats {

    long programs = 0, passed = 0, cycles = 0, instructions = 0;
    std::map<int, long> failOpcode;       // Opcode of the instruction that failed first
    std::map<std::string, long> failKind;
    std::map<std::string, long> known;    // Tolerated known differences
    long executed[256] = { };             // Compared instructions per opcode
    long halts = 0;                       // Compared JAM halts (each left with a soft reset)
    long stalls = 0;                      // Compared cycles in which RDY stalled the CPU
    std::vector<std::string> reports;     // Failure reports (printed after the progress row)
};

static int runProgram(const Options &opt, int nr, std::mt19937_64 &rng, Stats &stats)
{
    static TestCPU cpu;
    Netlist net;

    // Random memory without JAM opcodes (unless requested) and without the contention opcodes
    for (int i = 0; i < 65536; i++) {

        u8 b;
        do { b = u8(rng()); } while ((!opt.jam && isJam(b)) || (!opt.contention && isContention(b)));
        memory[i] = b;
    }

    /* Reset both CPUs. The netlist has released the RESET line. It runs one
     * more cycle of the undefined activity it shows while RESET is low, and
     * starts the reset sequence afterwards. Peddle's registers are set to the
     * netlist's power-up values, which differ from the cleared state.
     */
    net.init();
    net.cycle();
    cpu.setModel(CPUModel::MOS_6502);
    memcpy(cpu.ram, memory, sizeof(cpu.ram));
    cpu.hardReset();
    cpu.setA(readA(net.state));
    cpu.setX(readX(net.state));
    cpu.setY(readY(net.state));
    cpu.setSP(readSP(net.state));
    cpu.setP(readP(net.state) | 0x30);  // Bits 4 and 5 don't exist in the chip
    cpu.jammed = false;
    cpu.log.clear();

    std::vector<std::string> history;
    bool booting = true;            // Reset sequence in progress
    int instr = 0;
    u8 opcode = 0;
    u16 instrAddr = 0;
    std::mt19937_64 pins(opt.seed * 7919 + nr);
    int irqHold = 0, nmiHold = 0, rdyHold = 0;
    std::vector<Cycle> stalled;     // Netlist cycles in which Peddle was stalled by RDY
    bool netRdyLow = false;         // State of the netlist's RDY pin (see below)
    bool irqDelayed = false;        // IRQ release delayed because of RDY (see below)
    u16 lastRead = 0;               // Address of Peddle's last read access
    bool compareNext = false;
    bool lastVectorRead = false;    // Last cycle read $FFFF
    std::array<u8, 5> snap = { };
    u8 prevOpcode = opcode;
    int haltCycles = -1;            // Remaining cycles to compare in the JAM halt (-1 = not halted)
    bool resetSync = false;         // First (possibly stalled) cycle of a reset sequence (see below)

    auto fail = [&](const std::string &kind, const std::string &msg) {

        stats.failKind[kind]++;
        stats.failOpcode[opcode]++;
        if (opt.verbose) {

            char buf[256];
            snprintf(buf, sizeof(buf), "Program %d, instruction %d ($%04X: opcode %02X, start A=%02X X=%02X Y=%02X S=%02X P=%02X): %s",
                     nr, instr, instrAddr, opcode, snap[0], snap[1], snap[2], snap[3], snap[4], msg.c_str());
            std::string report = buf;
            if (opt.verbose > 1) for (auto &h : history) report += "\n    " + h;
            stats.reports.push_back(report);
        }
        net.destroy();
        return 1;
    };

    /* Compares the registers. The 6502 writes the result of an instruction
     * back while it fetches the next opcode. Hence, the netlist is compared one
     * cycle after the opcode fetch, with Peddle's registers taken right before
     * the fetch. The comparison takes place in this cycle even if Peddle is
     * stalled by RDY, because the netlist continues to execute internally.
     */
    auto compareRegisters = [&]() {
        compareNext = false;
        u8 na = readA(net.state), nx = readX(net.state), ny = readY(net.state);
        u8 ns = readSP(net.state), np = readP(net.state) & 0xCF;
        u8 pa = snap[0], px = snap[1], py = snap[2], ps = snap[3], pp = snap[4];

        if (na != pa || nx != px || ny != py || ns != ps || np != pp) {

            char buf[160];
            snprintf(buf, sizeof(buf), "registers differ: net A=%02X X=%02X Y=%02X S=%02X P=%02X, peddle A=%02X X=%02X Y=%02X S=%02X P=%02X",
                     na, nx, ny, ns, np, pa, px, py, ps, pp);
            opcode = prevOpcode;
            return fail("registers", buf);
        }
        return 0;
    };

    for (long cyc = 0; instr < opt.instructions; cyc++) {

        // Drive the interrupt pins (low active) on both CPUs
        if (opt.irq && !booting) {
            if (irqHold == 0 && pins() % 64 == 0) { irqHold = 1 + int(pins() % 12); net.setPin(NODE_IRQ, false); cpu.pullDownIrqLine(1); history.push_back("--- IRQ low"); }
            else if (irqHold > 0 && --irqHold == 0) {

                /* Known difference: If RDY stalls the last cycle of an
                 * instruction, the netlist polls the interrupt lines in each
                 * stalled cycle. Peddle polls once when the cycle is executed.
                 * Hence, an IRQ that ends during the stall is lost in Peddle.
                 * This can't happen on a C64, where the IRQ line stays low
                 * until the CPU acknowledges the interrupt. Hence, the line
                 * isn't released while RDY is low.
                 */
                if (cpu.getRdyLine()) {
                    if (!irqDelayed) stats.known["IRQ release delayed (RDY low)"]++;
                    irqHold = 1; irqDelayed = true;
                } else {
                    net.setPin(NODE_IRQ, true); cpu.releaseIrqLine(1); history.push_back("--- IRQ high");
                    irqDelayed = false;
                }
            }
        }
        if (opt.nmi && !booting) {
            if (nmiHold == 0 && pins() % 256 == 0) { nmiHold = 1 + int(pins() % 4); net.setPin(NODE_NMI, false); cpu.pullDownNmiLine(1); history.push_back("--- NMI low"); }
            else if (nmiHold > 0 && --nmiHold == 0) {

                /* Known difference: The IRQ, BRK and reset sequences clear a
                 * pending NMI while fetching the vector. The NMI is triggered anyway
                 * if the line is still low afterwards. perfect6502 checks the
                 * line one cycle later than Peddle. Hence, don't release the
                 * line right after the vector has been fetched.
                 */
                if (lastVectorRead) { nmiHold = 1; stats.known["NMI release delayed"]++; }
                else { net.setPin(NODE_NMI, true); cpu.releaseNmiLine(1); history.push_back("--- NMI high"); }
            }
        }

        bool peddleSync = cpu.atFetch();
        if (peddleSync) booting = false;

        // Peddle's registers at the instruction boundary
        if (peddleSync) {
            snap = { cpu.getA(), cpu.getX(), cpu.getY(), cpu.getSP(), u8(cpu.getP() & 0xCF) };
        }

        Cycle n = net.cycle();


        // Like after power-up, the netlist signals SYNC in the first cycle of a reset sequence
        if (resetSync) n.sync = false;

        if (booting) {

            /* The netlist's PC at the beginning of the reset sequence stems
             * from the undefined activity while RESET was low. Start Peddle
             * at the same address. Furthermore, the netlist signals SYNC in
             * the first cycle (an opcode fetch of the injected BRK), which
             * Peddle does not.
             */
            if (cyc == 0) { cpu.setPC(n.addr); cpu.setPC0(n.addr); }
            n.sync = false;
        }

        // The halt state reads $FFFF permanently, which is no vector fetch
        lastVectorRead = haltCycles < 0 && !n.write && (n.addr == 0xFFFF || n.addr == 0xFFFC || n.addr == 0xFFFD);
        /* Drive the RDY line the way VirtualC64 does: The VICII changes the
         * line in the first clock phase of the cycle, and the CPU executes the
         * cycle in the second clock phase. Peddle stalls a read cycle if RDY
         * is low in this cycle.
         */
        cpu.onPhi1 = [&]() {

            if (opt.rdy && !booting) {

                /* Known difference: If RDY stalls the fetch of the high byte
                 * of an interrupt or reset vector, the netlist clears the NMI
                 * latch in the first stalled cycle and keeps polling NMI. An
                 * NMI that arrives during the stall is taken right after the
                 * sequence. Peddle clears the latch when the cycle is
                 * executed. Hence, RDY isn't pulled down in this cycle when
                 * NMIs are tested.
                 */
                bool vectorHigh = lastRead == 0xFFFA || lastRead == 0xFFFC || lastRead == 0xFFFE;

                if (rdyHold == 0 && pins() % 48 == 0) {
                    if (opt.nmi && vectorHigh) {
                        stats.known["RDY not pulled during vector fetch"]++;
                    } else {
                        // Short stalls and, sometimes, long ones like a C64 bad line (40 cycles)
                        rdyHold = pins() % 4 == 0 ? 40 + int(pins() % 4) : 1 + int(pins() % 8);
                        cpu.pullDownRdyLine(1); history.push_back("--- RDY low");
                    }
                }
                else if (rdyHold > 0 && --rdyHold == 0) { cpu.releaseRdyLine(1); history.push_back("--- RDY high"); }
            }
        };
        cpu.executeCycle();
        cpu.onPhi1 = nullptr;
        stats.cycles++;

        /* While RDY is low, Peddle skips read cycles without a bus access. The
         * netlist repeats the read instead. The repeated reads are compared
         * with the access Peddle performs when it continues.
         */
        /* The netlist samples its RDY pin before the runner's cycle starts. If
         * the pin is low, the netlist holds the access of the previous cycle
         * (if it was a read). Hence, the netlist's pin follows Peddle's line
         * with a delay of one cycle. As a result, the netlist repeats the read
         * that Peddle performs when RDY is released.
         */
        if (netRdyLow != bool(cpu.getRdyLine())) { netRdyLow = !netRdyLow; net.setPin(NODE_RDY, !netRdyLow); }

        if (cpu.log.empty() && cpu.getRdyLine()) {

            history.push_back("net " + str(n) + "   peddle (stalled)");
            if (history.size() > size_t(opt.verbose > 2 ? 80 : 20)) history.erase(history.begin());
            stalled.push_back(n);
            stats.stalls++;
            if (compareNext) { if (int r = compareRegisters()) return r; }
            continue;
        }

        if (cpu.log.size() != 1) {
            return fail("bus count", "Peddle performed " + std::to_string(cpu.log.size()) + " bus accesses in one cycle");
        }
        Cycle p = cpu.log[0];
        p.sync = peddleSync;
        cpu.log.clear();
        resetSync = false;
        lastRead = p.write ? 0 : p.addr;

        history.push_back("net " + str(n) + "   peddle " + str(p));
        if (history.size() > size_t(opt.verbose > 2 ? 80 : 20)) history.erase(history.begin());

        /* The first stalled cycle is the access the netlist performs before
         * it sees RDY. It is a read. The following cycles repeat the read that
         * Peddle performs when it continues. Note: Peddle performs no bus
         * accesses while it is stalled. Hence, it doesn't emulate the side
         * effects of the stalled reads.
         */
        for (size_t i = 0; i < stalled.size(); i++) {

            auto &s = stalled[i];
            if (s.write || p.write || (i > 0 && (s.addr != p.addr || s.sync != p.sync))) {
                return fail("rdy", "stalled cycle differs: net " + str(s) + ", peddle continues with " + str(p));
            }
        }
        stalled.clear();

        if (n.addr != p.addr || n.write != p.write || n.data != p.data || n.sync != p.sync) {
            std::string kind = n.sync != p.sync ? "sync" : n.write != p.write ? "direction" : n.addr != p.addr ? "address" : "data";
            return fail(kind, "bus differs: net " + str(n) + ", peddle " + str(p));
        }

        if (compareNext) { if (int r = compareRegisters()) return r; }

        if (n.sync && !opt.contention && isContention(memory[n.addr])) {

            // The program has created an opcode that is not compared
            stats.known["ended at contention opcode"]++;
            net.destroy();
            return 0;
        }

        /* Compare the halt state for a number of cycles once Peddle has
         * executed a JAM opcode. Note that a fetched JAM opcode is not
         * executed if an interrupt is pending. The bus comparison ensures that
         * the netlist halts as well.
         */
        if (cpu.jammed && haltCycles < 0) haltCycles = JAM_CYCLES;
        if (haltCycles > 0 && --haltCycles == 0) {

            if (!cpu.isHalted()) return fail("jam", "Peddle has not halted");
            stats.halts++;

            /* Known difference: When JAM $B2 is left with a reset, the netlist
             * loads X with a value from the data bus (and sets N and Z
             * accordingly). This is not emulated.
             */
            if (opcode == 0xB2) {

                stats.known["ended at JAM $B2 (X changes on reset)"]++;
                net.destroy();
                return 0;
            }

            /* Leave the halt state with a reset. The netlist's RES line is
             * pulled low for a random number of cycles. Peddle doesn't emulate
             * the RES line. It starts the reset sequence with softReset() when
             * the line is released. The netlist runs one more cycle before the
             * sequence starts. Peddle has to keep the registers and the
             * program counter, which is compared by the dummy reads of the
             * reset sequence.
             */
            int low = 2 + int(pins() % 5);
            if (rdyHold) { rdyHold = 0; cpu.releaseRdyLine(1); }
            if (netRdyLow) { netRdyLow = false; net.setPin(NODE_RDY, true); }
            net.setPin(NODE_RES, false);
            for (int i = 0; i < low; i++) net.cycle();
            net.setPin(NODE_RES, true);
            net.cycle();
            cpu.softReset();
            cpu.jammed = false;
            haltCycles = -1;
            resetSync = true;
            history.push_back("--- RES low for " + std::to_string(low) + " cycles, soft reset");
        }

        if (n.sync) {

            compareNext = true;
            stats.executed[memory[n.addr]]++;
            instr++;
            stats.instructions++;
            prevOpcode = opcode;
            opcode = memory[n.addr];
            instrAddr = n.addr;
        }

    }

    net.destroy();
    return 0;
}

int main(int argc, char *argv[])
{
    Options opt;

    for (int i = 1; i < argc; i++) {

        std::string a = argv[i];
        auto next = [&]() { return i + 1 < argc ? atol(argv[++i]) : 0; };

        if (a == "--seed") opt.seed = next();
        else if (a == "--programs") opt.programs = int(next());
        else if (a == "--instructions") opt.instructions = int(next());
        else if (a == "--contention") opt.contention = true;
        else if (a == "--irq") opt.irq = true;
        else if (a == "--nmi") opt.nmi = true;
        else if (a == "--jam") opt.jam = true;
        else if (a == "--rdy") opt.rdy = true;
        else if (a == "-v") opt.verbose = int(next());
        else if (a == "--help") {
            printf("Usage: randomperfect6502 [options]\n"
                   "  --seed <n>           Random seed (default 1)\n"
                   "  --programs <n>       Number of random programs (default 100)\n"
                   "  --instructions <n>   Instructions per program (default 1000)\n"
                   "  --irq                Pulse the IRQ line at random times\n"
                   "  --nmi                Pulse the NMI line at random times\n"
                   "  --jam                Include JAM opcodes in the random memory\n"
                   "  --rdy                Pull down the RDY line at random times\n"
                   "  --contention         Include ANC, ALR, ARR, ANE, LXA, SBX, LAS\n"
                   "  -v <n>               1: list failures, 2: also the last 20 bus cycles, 3: the last 80\n");
            return 0;
        }
        else { printf("Unknown option %s\n", a.c_str()); return 1; }
    }

    printBanner("Random test: Peddle vs. perfect6502 (transistor-level NMOS 6502)");
    printSetting("Core under test", "Peddle %s", Peddle::build().c_str());
    printSetting("Reference", "perfect6502 netlist simulation");
    printf("\n");
    printSetting("Programs", "%d", opt.programs);
    printSetting("Instructions", "%d per program", opt.instructions);
    printSetting("Random seed", "%llu", (unsigned long long)opt.seed);
    printSetting("Interrupts", "%s", opt.irq && opt.nmi ? "IRQ and NMI" : opt.irq ? "IRQ" : opt.nmi ? "NMI" : "none");
    printSetting("RDY line", "%s", opt.rdy ? "pulled down at random times" : "inactive");
    printSetting("JAM opcodes", "%s", opt.jam ? "included" : "excluded");
    printSetting("Contention", "%s", opt.contention ? "included" : "excluded");
    printf("\n");

    std::mt19937_64 rng(opt.seed);
    Stats stats;

    printf("%11s CPU : ", "6502"); fflush(stdout);
    Progress progress;
    auto start = clock();

    for (int p = 0; p < opt.programs; p++) {

        stats.programs++;
        if (runProgram(opt, p, rng, stats) == 0) stats.passed++;
        progress.update(100.0 * (p + 1) / opt.programs);
    }
    progress.finish();

    auto elapsed = double(clock() - start) / double(CLOCKS_PER_SEC);
    if (stats.passed == stats.programs) {
        printf(" PASSED  (%.2fs)\n", elapsed);
    } else {
        printf(" FAILED  (%.2fs)\n", elapsed);
    }
    for (auto &r : stats.reports) printf("\n%s\n", r.c_str());

    printf("\n%ld of %ld programs passed (%ld instructions, %ld cycles compared)\n",
           stats.passed, stats.programs, stats.instructions, stats.cycles);
    if (stats.stalls) printf("  RDY stall cycles compared: %ld\n", stats.stalls);
    if (stats.halts) printf("  JAM halts compared: %ld (%d cycles each, left with a soft reset)\n", stats.halts, JAM_CYCLES);
    for (auto &[k, v] : stats.failKind) printf("  %-12s %ld\n", k.c_str(), v);
    for (auto &[k, v] : stats.known) printf("  known: %s (%ld times)\n", k.c_str(), v);
    int covered = 0; long minimum = -1; int minOp = 0;
    for (int i = 0; i < 256; i++) {
        if (stats.executed[i]) { covered++; if (minimum < 0 || stats.executed[i] < minimum) { minimum = stats.executed[i]; minOp = i; } }
    }
    printf("Opcodes covered: %d (rarest: %02X with %ld instructions)\n", covered, minOp, minimum);
    if (!stats.failOpcode.empty()) {
        printf("First failing opcode:");
        for (auto &[k, v] : stats.failOpcode) printf(" %02X:%ld", k, v);
        printf("\n");
    }

    printf("\n");
    printf("All tests completed\n");
    return stats.passed == stats.programs ? 0 : 1;
}
