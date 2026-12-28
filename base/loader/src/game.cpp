#include "ol_loader/game.hpp"

#include <algorithm>
#include <bit>
#include <iterator>
#include <map>
#include <string_view>
#include <vector>

#include "ol_loader/log.hpp"
#include "ol_loader/verify.hpp"

namespace ol::loader {

namespace {

/* A native's handler has its uid as a constant where it complains about wrong arguments, which can be several KB in
 * (at most about 0x2990 seen). This reads in parts and stops at the first match, or at the first part that will not
 * read. Uids are unique, so running into the next handler cannot match by mistake. */
bool hasUid(const Process &process, uint64_t handler, uint64_t uid) {
    constexpr size_t longest = 0x3000;
    constexpr size_t part = 0x400;
    std::vector<uint8_t> code;
    while (code.size() < longest) {
        const size_t have = code.size();
        code.resize(have + part);
        if (!process.readBytes(handler + have, std::span(code).subspan(have))) {
            return false;
        }
        if (containsUid(code, uid)) {
            return true;
        }
    }
    return false;
}

bool isKnownNative(const Build &build, uint32_t index) {
    return offsetEntries[index].kind == OffsetKind::Native && build.value[index] != unknownOffset;
}

bool isInPlace(const Game &game, const Build &build, uint32_t index) {
    return offsetEntries[index].uid == 0 ||
           hasUid(game.process, build.entry(index, game.base), offsetEntries[index].uid);
}

/* The base cannot work without its natives. The menu can: it has items that turn grey. */
bool isOfMenu(uint32_t index) {
    return std::string_view(offsetEntries[index].name).starts_with("menu::");
}

struct NativeCode {
    uint64_t start = 0;
    std::vector<uint8_t> bytes;
};

NativeCode readNativeCode(const Game &game) {
    constexpr uint64_t margin = 0x100000;
    constexpr size_t part = 0x4000;
    uint64_t first = UINT64_MAX;
    uint64_t last = 0;
    for (uint32_t i = 0; i < offsetCount; i++) {
        if (isKnownNative(*game.build, i) && !isOfMenu(i)) {
            const uint64_t address = game.build->entry(i, game.base);
            first = std::min(first, address);
            last = std::max(last, address);
        }
    }
    if (last == 0) {
        return {};
    }
    NativeCode code = {.start = std::max((first - margin) / part * part, game.base), .bytes = {}};
    const uint64_t end = std::min(last + margin, game.address(addresses::codeEnd));
    code.bytes.resize(end - code.start);
    for (size_t at = 0; at < code.bytes.size(); at += part) {
        const auto page = std::span(code.bytes).subspan(at, std::min(part, code.bytes.size() - at));
        if (!game.process.readBytes(code.start + at, page)) {
            std::ranges::fill(page, uint8_t{0});
        }
    }
    return code;
}

std::map<uint64_t, uint64_t> searchNatives(const Game &game, const NativeCode &code) {
    std::map<uint64_t, uint64_t> places;
    for (const FoundNative &native : findNatives(code.bytes)) {
        const auto [place, isNew] = places.try_emplace(native.uid, code.start + native.start);
        if (!isNew && place->second != code.start + native.start) {
            place->second = 0;
        }
    }
    int32_t known = 0;
    int32_t same = 0;
    int32_t different = 0;
    for (uint32_t i = 0; i < offsetCount; i++) {
        if (!isKnownNative(*game.build, i) || isOfMenu(i)) {
            continue;
        }
        known++;
        const auto place = places.find(offsetEntries[i].uid);
        if (place != places.end()) {
            if (place->second == game.build->entry(i, game.base)) {
                same++;
            } else {
                different++;
                log("natives: search diff ", offsetEntries[i].name, ": found ", Hex{place->second}, " expected ",
                    Hex{game.build->entry(i, game.base)});
            }
        }
    }
    log("natives: found ", places.size(), " in the code; of the ", known, " known ones ", same, " match and ", different,
        " differ");
    if (same * 10 < known * 9 || different > 10) {
        log("natives: the search is not reliable here, so its results are not used");
        return {};
    }
    return places;
}

void logMissingUid(const NativeCode &code, uint64_t base, const OffsetEntry &entry, bool duplicate) {
    if (duplicate) {
        log("natives: ", entry.name, " matched more than once in scan");
        return;
    }
    if (entry.uid == 0) {
        return;
    }
    const auto wanted = std::bit_cast<std::array<uint8_t, sizeof entry.uid>>(entry.uid);
    const auto match = std::ranges::search(code.bytes, wanted);
    if (match.empty()) {
        log("natives: ", entry.name, " uid ", Hex{entry.uid}, " not in scanned range ",
            Hex{code.start - base}, "..", Hex{code.start + code.bytes.size() - base});
        return;
    }
    const auto at = static_cast<size_t>(match.begin() - code.bytes.begin());
    const size_t from = at > 16 ? at - 16 : 0;
    const size_t to = std::min(code.bytes.size(), at + 16);
    char hex[128];
    TextWriter out(hex);
    for (size_t i = from; i < to; i++) {
        constexpr char digits[] = "0123456789abcdef";
        out.append(digits[code.bytes[i] >> 4], digits[code.bytes[i] & 0xf]);
        if (i + 1 < to) {
            out.append(' ');
        }
    }
    log("natives: ", entry.name, " raw uid at ", Hex{code.start + at - base}, " bytes: ", out.text());
}

/* The routines that the game's data leads to, for when its code is hidden. */
struct KnownSlot {
    const char *name;
    AddressId place;
    AddressId routine;
};

constexpr KnownSlot knownSlots[] = {
    {.name = "script", .place = addresses::scriptSlot, .routine = addresses::scriptRoutine},
    {.name = "render", .place = addresses::acquireSlot, .routine = addresses::acquireRoutine},
    {.name = "image", .place = addresses::imageSlot, .routine = addresses::imageRoutine},
    {.name = "sound", .place = addresses::soundSlot, .routine = addresses::soundRoutine},
};

uint64_t valueOf(const Game &game, const KnownSlot &slot) {
    return game.process.readPointer(game.address(slot.place));
}

/* Each version has another amount of code. */
bool hasCodeSizeOf(const Game &game, const Build &build) {
    const uint64_t size = build.entry(addresses::codeEnd.index, game.base) - game.base;
    const std::vector<MemoryRange> memory = game.process.memory();
    const auto code = std::ranges::find(memory, game.base, &MemoryRange::start);
    return code != memory.end() && code->end == game.base + remote::wholePages(size);
}

/* Without a version to go by, the build whose code fits. */
const Build *guessBuild(const Game &game) {
    for (const Build &build : builds) {
        const bool fits =
            game.process.hidesCode() ? hasCodeSizeOf(game, build) : isInPlace(game, build, natives::playerHandle.index);
        if (build.hasTitle(game.title) && fits) {
            return &build;
        }
    }
    return nullptr;
}

template <typename... Parts> std::string join(const Parts &...parts) {
    char text[256];
    TextWriter(text).append(detail::asText(parts)..., "");
    return text;
}

/* Whether the game's code and the controller's slot are as expected. */
void checkCode(GameCheck &check) {
    Game &game = check.game;
    int32_t total = 0;
    int32_t matched = 0;
    for (uint32_t i = 0; i < offsetCount; i++) {
        if (isKnownNative(*game.build, i) && !isOfMenu(i)) {
            total++;
            matched += isInPlace(game, *game.build, i) ? 1 : 0;
        }
    }

    const uint64_t stubAddress = game.address(addresses::padStub);
    const uint64_t slotAddress = game.address(addresses::padSlot);
    const auto stub = game.process.read<ImportStub>(stubAddress);
    const auto slot = game.process.read<uint64_t>(slotAddress);
    const bool isStubGood = stub && isImportStub(*stub, stubAddress, slotAddress);
    const bool isSlotGood = slot && isImportLoaded(*slot, game.base, stubAddress);
    const bool isPadLoaded = game.process.libraryFunction("libScePad.sprx", "scePadReadState", "YndgXqQVV7c") != 0;

    check.state = matched == total && isStubGood && isSlotGood ? GameState::Ready : GameState::NotReady;
    check.detail = join(game.title, " ", game.build->version, ", pid ", game.process.id(), ", base ", Hex{game.base},
                        ": natives ", matched, "/", total, ", controller stub ", isStubGood ? "ok" : "MISMATCH",
                        ", slot ", isSlotGood ? "ok" : "not ready", isPadLoaded ? "" : " (scePadReadState not found)");
}

/* The same without reading any code. */
void checkData(GameCheck &check) {
    const Game &game = check.game;
    const bool isSizeGood = hasCodeSizeOf(game, *game.build);
    const auto matched = static_cast<int32_t>(std::ranges::count_if(
        knownSlots, [&](const KnownSlot &slot) { return isExpectedIn(game, valueOf(game, slot), slot.routine); }));
    const auto total = static_cast<int32_t>(std::size(knownSlots));
    const auto pad = game.process.read<uint64_t>(game.address(addresses::padSlot));
    const bool isPadGood = pad && isImportLoaded(*pad, game.base, game.address(addresses::padStub));

    check.state = isSizeGood && matched == total && isPadGood ? GameState::Ready : GameState::NotReady;
    check.detail = join(game.title, " ", game.build->version, ", pid ", game.process.id(), ", base ", Hex{game.base},
                        ": the code is hidden, its size ", isSizeGood ? "ok" : "MISMATCH", ", routines ", matched, "/",
                        total, ", controller ", isPadGood ? "ok" : "not ready");
}

} // namespace

bool isExpectedIn(const Game &game, uint64_t slotValue, AddressId routine) {
    /* Other tools map their code right behind the image. */
    constexpr uint64_t behindImage = 0xe880000;
    return slotValue == game.address(routine) ||
           (slotValue != 0 && (!isInImage(game.base, slotValue) || slotValue >= game.base + behindImage));
}

GameCheck checkGame() {
    GameCheck check;
    if (!gainDebuggerRights()) {
        check.detail = "could not gain debugger rights";
        return check;
    }
    const std::optional<RunningTitle> running = findRunningTitle(titleIds);
    if (!running) {
        check.detail = "the game is not running";
        return check;
    }

    Game &game = check.game;
    game.process = running->process;
    game.title = running->title;
    if (const std::optional<std::string> version = installedVersion(game.title)) {
        check.version = *version;
        game.build = findBuild(game.title, *version);
        if (!game.build) {
            check.state = GameState::Unsupported;
            check.detail = join(game.title, " ", *version, " is not supported");
            return check;
        }
    }

    check.state = GameState::NotReady;
    game.base = game.process.base();
    if (game.base == 0) {
        check.detail = join("pid ", game.process.id(), " has no known map base");
        return check;
    }
    game.process.lookAtCode();
    if (!game.build) {
        game.build = guessBuild(game);
    }
    if (!game.build) {
        check.detail = join(game.title, ": could not read the game version, and its code matches no supported one");
        return check;
    }
    if (game.process.hidesCode()) {
        checkData(check);
    } else {
        checkCode(check);
    }
    return check;
}

void settleNatives(Game &game) {
    game.natives.assign(offsetCount, 0);
    if (game.process.hidesCode()) {
        int32_t unknown = 0;
        for (uint32_t i = 0; i < offsetCount; i++) {
            if (isKnownNative(*game.build, i)) {
                game.natives[i] = game.build->entry(i, game.base);
            } else if (offsetEntries[i].kind == OffsetKind::Native) {
                unknown++;
            }
        }
        log("natives: by the files alone; ", unknown, " are not known for this version, their items are grey");
        return;
    }
    std::vector<uint32_t> missing;
    for (uint32_t i = 0; i < offsetCount; i++) {
        if (offsetEntries[i].kind != OffsetKind::Native) {
            continue;
        }
        if (isKnownNative(*game.build, i) && (!isOfMenu(i) || isInPlace(game, *game.build, i))) {
            game.natives[i] = game.build->entry(i, game.base);
        } else {
            missing.push_back(i);
        }
    }
    if (missing.empty()) {
        return;
    }
    const NativeCode code = readNativeCode(game);
    const std::map<uint64_t, uint64_t> places = searchNatives(game, code);
    for (const uint32_t index : missing) {
        const OffsetEntry &entry = offsetEntries[index];
        const auto place = places.find(entry.uid);
        if (place != places.end() && place->second != 0) {
            game.natives[index] = place->second;
            log("natives: ", entry.name, " is at ", Hex{place->second});
        } else {
            log("natives: ", entry.name, " was not found, its items are grey");
            logMissingUid(code, game.base, entry, place != places.end() && place->second == 0);
        }
    }
}

void logMismatches(const Game &game) {
    if (!game.build || game.base == 0) {
        return;
    }
    if (game.process.hidesCode()) {
        for (const KnownSlot &slot : knownSlots) {
            log("probe: the ", slot.name, " slot holds ", Hex{valueOf(game, slot)}, ", the routine is at ",
                Hex{game.address(slot.routine)});
        }
        return;
    }
    for (uint32_t i = 0; i < offsetCount; i++) {
        if (isKnownNative(*game.build, i) && !isInPlace(game, *game.build, i)) {
            log("probe: ", offsetEntries[i].name, " is not at ", Hex{game.build->value[i]});
        }
    }
}

} // namespace ol::loader
