#include "ol_loader/inject.hpp"

#include <array>
#include <vector>

#include <unistd.h>

#include "ol_loader/log.hpp"
#include "ol_loader/stub.hpp"
#include "ol_loader/verify.hpp"

namespace ol::loader {

namespace {

/* The unused code space for the stub. */
using Cave = std::array<uint8_t, 0x80>;

/* Looks for it between the end of the game's code and the end of the page. Returns 0 when there is none. */
uint64_t findCave(const Game &game) {
    constexpr uint64_t mappedPage = 0x4000; /* the console maps files in larger pages than the processor's */
    const uint64_t codeEnd = game.address(addresses::codeEnd);
    const uint64_t start = (codeEnd + sizeof(Cave)) / sizeof(Cave) * sizeof(Cave);
    const uint64_t end = (codeEnd + mappedPage - 1) / mappedPage * mappedPage;
    std::vector<uint8_t> room(end - start);
    if (!game.process.readBytes(start, room)) {
        return 0;
    }
    const std::optional<size_t> place = findUnusedRoom(room, sizeof(Cave));
    return place ? start + *place : 0;
}

/* Waits for the game's thread to store the address at the start of the memory. */
bool waitForGame(const Process &process, const SharedMemory &memory, uint64_t place) {
    constexpr int mostTries = 500;
    constexpr useconds_t pause = 10'000;
    for (int i = 0; i < mostTries && !process.isGone(); i++) {
        if (memory.firstNumber() == place) {
            return true;
        }
        usleep(pause);
    }
    return false;
}

/* Lets the game's thread run the stub, in place of the call at the frame hook. */
bool runStub(const Process &process, uint64_t hook, const CallCode &original, uint64_t stub, const SharedMemory &memory,
             uint64_t place) {
    if (!process.patch(hook, encodeCall(hook, stub))) {
        log("alloc: could not patch the frame hook site");
        return false;
    }
    const bool isMapped = waitForGame(process, memory, place);
    if (!process.patch(hook, original)) {
        log("alloc: could not restore the frame hook site ", Hex{hook});
    }
    if (!isMapped) {
        log("alloc: the game did not open the shared memory");
    }
    return isMapped;
}

std::optional<uint64_t> choosePlace(const Game &game, size_t size) {
    const std::vector<MemoryRange> used = game.process.memory();
    if (!isInside(used, game.base)) {
        log("alloc: cannot tell what memory pid ", game.process.id(), " uses, trying ", Hex{usualRegion});
    }
    const std::optional<uint64_t> place = chooseRegion(game.base, size, used);
    if (!place) {
        log("alloc: no free place near the game at ", Hex{game.base});
    }
    return place;
}

struct HookSite {
    uint64_t address = 0;
    uint64_t target = 0;
    CallCode original = {};
    bool chained = false;
};

/* Picks an unhooked lock call first (frame_hook, then second_frame_hook); if both are already patched by another tool,
 * chains the existing call target so both tools coexist cleanly. */
std::optional<HookSite> chooseAllocHook(const Game &game, uint64_t lockAcquire) {
    const std::array<AddressId, 2> candidates = {addresses::frameHook, addresses::secondFrameHook};
    std::optional<HookSite> fallback;
    for (const AddressId id : candidates) {
        const uint64_t address = game.address(id);
        const auto code = game.process.read<CallCode>(address);
        if (!code) {
            continue;
        }
        if (isCall(*code, address, lockAcquire)) {
            if (address != game.address(addresses::frameHook)) {
                log("alloc: frame hook already in use, using second frame hook at ", Hex{address});
            }
            return HookSite{.address = address, .target = lockAcquire, .original = *code, .chained = false};
        }
        if (!fallback) {
            if (const std::optional<uint64_t> target = callTarget(*code, address)) {
                fallback = HookSite{.address = address, .target = *target, .original = *code, .chained = true};
            }
        }
    }
    if (fallback) {
        log("alloc: chaining frame hook site ", Hex{fallback->address}, " -> ", Hex{fallback->target});
    }
    return fallback;
}

bool mapAt(const Game &game, const SharedMemory &memory, uint64_t place) {
    const Process &process = game.process;
    const uint64_t lockAcquire = game.address(addresses::lockAcquire);
    const std::optional<HookSite> hook = chooseAllocHook(game, lockAcquire);
    if (!hook) {
        log("alloc: neither frame hook site is a callable lock call");
        return false;
    }
    const uint64_t cave = findCave(game);
    if (cave == 0) {
        log("alloc: no unused room after the game's code at ", Hex{game.address(addresses::codeEnd)});
        return false;
    }
    if (!isReachable(hook->address, cave)) {
        log("alloc: cave ", Hex{cave}, " is out of reach of ", Hex{hook->address});
        return false;
    }

    const SharedMemoryCalls calls = {
        .open = process.systemFunction("shm_open"),
        .map = process.systemFunction("mmap"),
        .close = process.systemFunction("close"),
    };
    if (calls.open == 0 || calls.map == 0 || calls.close == 0) {
        log("alloc: could not find shm_open, mmap or close in pid ", process.id());
        return false;
    }

    const size_t size = memory.bytes().size();
    const MachineCode stub =
        sharedMemoryStub(calls, SharedMemory::name, place, static_cast<uint32_t>(size), hook->target);
    if (stub.size() > sizeof(Cave)) {
        log("alloc: stub does not fit in the code cave");
        return false;
    }

    bool isMapped = false;
    if (process.patch(cave, stub)) {
        isMapped = runStub(process, hook->address, hook->original, cave, memory, place);
    } else {
        log("alloc: could not write the stub");
    }
    /* Any thread that is still in the stub gets time to leave it. */
    usleep(20'000);
    if (!process.patch(cave, Cave{})) {
        log("alloc: could not clear the code cave at ", Hex{cave});
    }
    if (isMapped) {
        log("alloc: shared ", Hex{size}, " bytes at ", Hex{place});
    }
    return isMapped;
}

} // namespace

std::optional<uint64_t> mapNearCode(const Game &game, const SharedMemory &memory) {
    const std::optional<uint64_t> place = choosePlace(game, memory.bytes().size());
    return place && mapAt(game, memory, *place) ? place : std::nullopt;
}

} // namespace ol::loader
