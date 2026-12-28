#include "teleport/collect.hpp"

#include "common/entity_extra.hpp"
#include "common/second_press.hpp"
#include "teleport/aim.hpp"
#include "teleport/finds.hpp"
#include "teleport/place_list.hpp"
#include "teleport/scan_list.hpp"

using namespace ol;

int32_t collectArrival;
const char *const collectArrivalNames[] = {"The best spot", "On the street", "On the roof", nullptr};

namespace {

constexpr int32_t exactPlace = 0;
constexpr int32_t groundThere = 1;
constexpr int32_t onTop = 2;

bool go(const Vec3 &place, Arrival how) {
    const bool goes = Player::teleport(place, how);
    if (!goes) {
        showHelp("Still on the way to the last place.");
    }
    return goes;
}

constexpr float noHeight = -1000.0F;

/* The height of the nearest place that has one. Nine of ten are right within 21 m, which is enough to load the world. */
float guessHeight(const Vec3 &spot) {
    float height = 0.0F;
    float nearest = 1e12F;
    for (const PlaceSection &section : placeSections) {
        for (const CatalogGroup &group : section.groups) {
            for (const CatalogEntry &entry : group.entries) {
                const Vec3 other = spotOf(entry);
                const float x = other.x - spot.x;
                const float y = other.y - spot.y;
                const float distance = (x * x) + (y * y);
                if (other.z > noHeight && distance < nearest) {
                    nearest = distance;
                    height = other.z;
                }
            }
        }
    }
    return height;
}

/* What is at a place, which decides where to stand. */
enum class Kind : uint8_t {
    Scan,     /* looked at from some metres away */
    Thing,    /* the same, but small, so never from far away */
    Wall,     /* the same, but also in a street next to a house */
    Item,     /* something on a floor */
    Building, /* seen from its street */
    High,     /* on top */
};

struct KindOfList {
    const char *name; /* of a section or of a list in it, which counts more */
    Kind kind;
};

constexpr KindOfList kindsOfLists[] = {
    {"Landmarks", Kind::Scan},
    {"Curiosities", Kind::Thing},
    {"Sculptures and Statues", Kind::Thing},
    {"Landmarks and Places", Kind::Scan},
    {"Street Art", Kind::Wall},
    {"Billboards and Murals", Kind::Wall},
    {"No Flusher Tags", Kind::Wall},
    {"Viewpoints", Kind::High},
    {"Base Jumps", Kind::High},
    {"Parachutes", Kind::High},
    {"Knife Flights", Kind::High},
    {"Under the Bridge Flights", Kind::High},
    {"Helipads", Kind::High},
    {"Banks", Kind::Building},
    {"Payday Loans", Kind::Building},
    {"Jewelry Stores", Kind::Building},
    {"Pawn Shops", Kind::Building},
    {"Shops and Garages", Kind::Building},
    {"Food and Drink", Kind::Building},
    {"World and Places", Kind::Building},
};

Kind kindOf(const CatalogEntry &entry) {
    for (const PlaceSection &section : placeSections) {
        for (const CatalogGroup &group : section.groups) {
            if (&entry < group.entries.begin() || &entry >= group.entries.end()) {
                continue;
            }
            const char *const names[] = {group.name, section.name};
            for (const char *name : names) {
                for (const KindOfList &list : kindsOfLists) {
                    if (sameText(name, list.name)) {
                        return list.kind;
                    }
                }
            }
        }
    }
    return Kind::Item;
}

Arrival arrivalFor(Kind kind, bool hasHeight) {
    if (collectArrival == onTop || (!hasHeight && kind == Kind::High)) {
        return Arrival::Ground;
    }
    if (collectArrival == groundThere) {
        return Arrival::Ground;
    }
    return hasHeight ? Arrival::OnFloor : Arrival::Ground;
}

constexpr Vec3 standing = {.z = 1.0F};
constexpr int32_t mostLists = 200;

/* The list that was used last, and the place in each of them. Both from 1; 0 before the first one. */
uint32_t tourList[1];
uint32_t tourNow[mostLists];

/* The lists of all sections, counted from 0. */
const CatalogGroup *listAt(int32_t index) {
    for (const PlaceSection &section : placeSections) {
        if (index >= 0 && index < section.groups.size()) {
            return &section.groups[index];
        }
        index -= section.groups.size();
    }
    return nullptr;
}

void rememberPlace(const CatalogEntry &entry) {
    const CatalogGroup *group = nullptr;
    for (int32_t i = 0; i < mostLists && (group = listAt(i)) != nullptr; i++) {
        if (&entry >= group->entries.begin() && &entry < group->entries.end()) {
            tourList[0] = static_cast<uint32_t>(i) + 1;
            tourNow[i] = static_cast<uint32_t>(&entry - group->entries.begin()) + 1;
            return;
        }
    }
}

const ScanTarget *faced; /* looked at when the player is there, or nullptr */

bool goToView(const ScanTarget &target) {
    const bool goes = go(target.view + standing, Arrival::OnFloor);
    if (goes) {
        faced = &target;
    }
    return goes;
}

/* --- What is done ------------------------------------------------------------------------------- */

constexpr int32_t mostPlaces = 12'288;
constexpr int32_t bitsEach = 32;
uint32_t doneBits[mostPlaces / bitsEach];    /* by the id of the entry */
uint32_t visitedBits[mostPlaces / bitsEach]; /* the same for where the menu took the player */
uint32_t markVersion[1];                     /* of the links to the game's records that made the marks */

constexpr const char *skipNames[] = {"Nothing", "What is found", "Found or visited", nullptr};
int32_t skips = 1;

bool isDone(const CatalogEntry &entry) {
    return entry.id < mostPlaces && ((doneBits[entry.id / bitsEach] >> (entry.id % bitsEach)) & 1U) != 0;
}

void setDone(const CatalogEntry &entry, bool done) {
    if (entry.id < mostPlaces) {
        const uint32_t bit = 1U << (entry.id % bitsEach);
        uint32_t &bits = doneBits[entry.id / bitsEach];
        bits = done ? bits | bit : bits & ~bit;
    }
}

bool isVisited(const CatalogEntry &entry) {
    return entry.id < mostPlaces && ((visitedBits[entry.id / bitsEach] >> (entry.id % bitsEach)) & 1U) != 0;
}

bool isSkipped(const CatalogEntry &entry) {
    constexpr int32_t foundOnes = 1;
    constexpr int32_t visitedToo = 2;
    return (skips >= foundOnes && isDone(entry)) || (skips == visitedToo && isVisited(entry));
}

int32_t countDone(const CatalogGroup &group) {
    int32_t count = 0;
    for (const CatalogEntry &entry : group.entries) {
        count += isDone(entry) ? 1 : 0;
    }
    return count;
}

/* The game keeps what was found, so those places are done too. */
int32_t markFinds() {
    int32_t marked = 0;
    for (const PlaceSection &section : placeSections) {
        for (const CatalogGroup &group : section.groups) {
            for (const CatalogEntry &entry : group.entries) {
                if (!isDone(entry) && isFound(entry)) {
                    setDone(entry, true);
                    marked++;
                }
            }
        }
    }
    for (const FindKind &kind : findKinds) { /* when all are found, it does not matter which is which */
        const FindCount count = countFinds(kind.records);
        if (count.all != kind.records.size() || count.found != count.all) {
            continue;
        }
        for (const uint16_t id : kind.entries) {
            const CatalogEntry entry = {.name = "", .id = id};
            if (!isDone(entry)) {
                setDone(entry, true);
                marked++;
            }
        }
    }
    return marked;
}

void readFinds() {
    const FindCount count = countFinds();
    if (count.all == 0) {
        showHelp("The game has no list of finds now. Try again when your save is loaded.");
        return;
    }
    const int32_t marked = markFinds();
    static char text[96];
    showHelp(TextWriter(text).append("New check marks: ", marked, ". The game counts ", count.found, " of ", count.all, " finds.").text());
}

uint32_t doneIcon(const CatalogEntry &entry) {
    return isDone(entry) ? icons::check : isVisited(entry) ? icons::eye : 0;
}

/* Which finds the game keeps a record of, for the text about a list. */
int32_t countLinked(const CatalogGroup &group) {
    int32_t count = 0;
    for (const CatalogEntry &entry : group.entries) {
        count += hasFind(entry) ? 1 : 0;
    }
    return count;
}

/* The nearest thing that the game just marked as found, when the menu does not know which one its record is. Only what is
 * found, not shops and the like, and nothing whose own record says otherwise. */
const CatalogEntry *findNearby(float &distance) {
    constexpr int32_t sectionsWithFinds = 3; /* Collecting, Collectible Cards, Loot and Weapons */
    constexpr float seenFrom = 20.0F;
    constexpr float reach = 6.0F;
    constexpr float floorHeight = 5.0F;
    const Vec3 player = Player::current().position();
    const CatalogEntry *nearest = nullptr;
    for (int32_t i = 0; i < sectionsWithFinds && i < placeSections.size(); i++) {
        for (const CatalogGroup &group : placeSections[i].groups) {
            for (const CatalogEntry &entry : group.entries) {
                const Vec3 way = spotOf(entry) - player;
                const float away = way.horizontalLength();
                if (away > seenFrom || (nearest != nullptr && away >= distance) || isDone(entry) || hasFind(entry)) {
                    continue;
                }
                const Kind kind = kindOf(entry);
                const bool isSeen = kind == Kind::Scan || kind == Kind::Thing || kind == Kind::Wall;
                const bool isOtherFloor = way.z > noHeight / 2.0F && __builtin_fabsf(way.z) > (isSeen ? seenFrom : floorHeight);
                if ((!isSeen && away > reach) || isOtherFloor) {
                    continue;
                }
                nearest = &entry;
                distance = away;
            }
        }
    }
    return nearest;
}

const CatalogEntry *entryWithId(uint32_t id) {
    for (const PlaceSection &section : placeSections) {
        for (const CatalogGroup &group : section.groups) {
            for (const CatalogEntry &entry : group.entries) {
                if (entry.id == id) {
                    return &entry;
                }
            }
        }
    }
    return nullptr;
}

/* The game just marked something as found. */
uint32_t findsSeen; /* since the arrival at a scan */

void markFound(uint32_t record) {
    findsSeen++;
    const CatalogEntry *marked = nullptr;
    float distance = 0.0F;
    for (const Find &find : allFinds) { /* a thing can be in two lists */
        const CatalogEntry *const entry = find.record == record ? entryWithId(find.entry) : nullptr;
        if (entry != nullptr) {
            setDone(*entry, true);
            marked = entry;
        }
    }
    const bool isLinked = marked != nullptr;
    if (!isLinked) {
        marked = findNearby(distance);
        if (marked != nullptr) {
            setDone(*marked, true);
        }
    }
    char number[9] = {};
    for (int32_t i = 0; i < 8; i++) {
        number[i] = "0123456789abcdef"[(record >> (28 - (4 * i))) & 0xfU];
    }
    char text[200];
    TextWriter out(text);
    out.append("find: record ", number).append(isLinked ? ", known" : ", not known");
    if (marked != nullptr) { /* with these lines the record can be linked for good */
        out.append(", place ", static_cast<int32_t>(marked->id), " ", marked->name).append(", away by ", static_cast<int32_t>(distance));
    }
    log(text);
}

/* Some places had the record of something else: up to 1.14.0 that of a basketball hoop, up to 1.33.3 that of a card
 * nearby. Their marks may be wrong. */
void dropWrongMarks() {
    constexpr uint32_t version = 2;
    constexpr uint16_t first[] = {3139, 3140, 3151, 3168, 3169, 5123, 5124, 5137, 5140, 5148,
                                  5154, 5160, 5162, 5168, 5178, 5182, 5187, 5191, 7406};
    constexpr uint16_t second[] = {3133, 4476, 4477, 4478, 4481, 4758, 4847, 5064, 5078, 5084, 5085, 5508, 5519, 5539,
                                   5554, 5563, 5573, 5577, 5592, 6860, 6893, 6921, 6922, 6923, 6929, 7331, 7335, 7349,
                                   7370, 7481, 7482, 7488, 7505, 7510, 7621, 7635, 7744, 7935, 7996, 7998, 8054, 8073,
                                   8098, 8114, 10221, 10241};
    const auto drop = [](List<const uint16_t> wrong) {
        for (const uint16_t id : wrong) {
            doneBits[id / bitsEach] &= ~(1U << (id % bitsEach));
        }
    };
    if (markVersion[0] < 1) {
        drop(first);
    }
    if (markVersion[0] < version) {
        drop(second);
        markVersion[0] = version;
    }
}

void forgetMarks() {
    static SecondPress second;
    if (!second.confirms("Press again to take away all check marks and eyes. What the game has on record comes back.")) {
        return;
    }
    for (uint32_t &bits : doneBits) {
        bits = 0;
    }
    for (uint32_t &bits : visitedBits) {
        bits = 0;
    }
    markFinds();
    showHelp("The marks are gone.");
}

/* Where the menu took the player, until they have been there for some seconds. */
struct Visit {
    const CatalogEntry *entry = nullptr;
    uint64_t since = 0;
} visit;

void updateVisit() {
    constexpr uint64_t longEnough = 5'000'000; /* microseconds */
    constexpr float close = 25.0F;
    if (visit.entry == nullptr) {
        return;
    }
    const uint64_t now = clockMicroseconds();
    if (Player::isTeleporting() || visit.since == 0) {
        visit.since = now;
    } else if (now - visit.since > longEnough) {
        if ((Player::current().position() - spotOf(*visit.entry)).horizontalLength() < close) {
            visitedBits[visit.entry->id / bitsEach] |= 1U << (visit.entry->id % bitsEach);
        }
        visit = {};
    }
}

/* The scans are in the lists of places too, with the same numbers. */
bool isSamePlace(const ScanTarget &target, const CatalogEntry &entry) {
    constexpr float close = 0.1F;
    const Vec3 spot = spotOf(entry);
    return __builtin_fabsf(spot.x - target.x) < close && __builtin_fabsf(spot.y - target.y) < close;
}

const CatalogEntry *entryOf(const ScanTarget &target) {
    for (const PlaceSection &section : placeSections) {
        for (const CatalogGroup &group : section.groups) {
            for (const CatalogEntry &entry : group.entries) {
                if (isSamePlace(target, entry)) {
                    return &entry;
                }
            }
        }
    }
    return nullptr;
}

/* What the phone can scan there, or nullptr. */
const ScanTarget *scanAt(const CatalogEntry &entry) {
    for (const List<const ScanTarget> &list : scanLists) {
        for (const ScanTarget &target : list) {
            if (isSamePlace(target, entry)) {
                return &target;
            }
        }
    }
    return nullptr;
}

/* The game's own data has the exact place of these, also the height. */
bool isArt(const ScanTarget &target) {
    constexpr int32_t artLists[] = {3, 5}; /* No Flusher tags and street art */
    for (const int32_t list : artLists) {
        for (const ScanTarget &art : scanLists[list]) {
            if (&art == &target) {
                return true;
            }
        }
    }
    return false;
}

bool goToTarget(const ScanTarget &target) {
    if (target.view.x != 0.0F) {
        return goToView(target);
    }
    if (isArt(target)) {
        return go({.x = target.x, .y = target.y, .z = target.z}, Arrival::OnFloor);
    }
    const Vec3 place = {.x = target.x, .y = target.y, .z = target.z + standing.z};
    return go(place, target.isInside ? Arrival::OnFloor : Arrival::Ground);
}

void goTo(const CatalogEntry &entry) {
    if (!Player::isTeleporting()) {
        rememberPlace(entry);
        visit = {.entry = entry.id < mostPlaces ? &entry : nullptr};
    }
    const Kind kind = kindOf(entry);
    const ScanTarget *const target = collectArrival == exactPlace ? scanAt(entry) : nullptr;
    if (target != nullptr) {
        goToTarget(*target);
        return;
    }
    Vec3 spot = spotOf(entry);
    const PlaceFloor floor = floorOf(entry);
    Arrival how = arrivalFor(kind, spot.z > noHeight);
    if (spot.z <= noHeight) {
        spot.z = guessHeight(spot);
    }
    if (floor == PlaceFloor::Roof && collectArrival == exactPlace) {
        how = Arrival::Ground;
    }
    go(spot + standing, how);
}

/* --- One after the other ----------------------------------------------------------------------- */

const CatalogGroup *tourGroup() {
    const auto list = static_cast<int32_t>(tourList[0]) - 1;
    return list < mostLists ? listAt(list) : nullptr;
}

void changePlace(int32_t by) {
    const CatalogGroup *const group = tourGroup();
    if (group == nullptr) {
        showHelp("Go to any place in Places and collectibles first. Its list goes on from there.");
        return;
    }
    if (Player::isTeleporting()) {
        showHelp("Still on the way to the last place.");
        return;
    }
    markFinds();
    const int32_t size = group->entries.size();
    int32_t next = static_cast<int32_t>(tourNow[tourList[0] - 1]) + by;
    while (by != 0 && next >= 1 && next <= size && isSkipped(group->entries[next - 1])) {
        next += by;
    }
    if (next > size) {
        showHelp("That was the last one in this list.");
        return;
    }
    goTo(group->entries[next < 1 ? 0 : next - 1]);
}

void goToNextPlace() {
    changePlace(1);
}

void goToPlaceAgain() {
    changePlace(0);
}

void goToPreviousPlace() {
    changePlace(-1);
}

/* Also takes the mark away again. */
void markPlace() {
    const CatalogGroup *const group = tourGroup();
    const int32_t now = group != nullptr ? static_cast<int32_t>(tourNow[tourList[0] - 1]) - 1 : -1;
    if (group == nullptr || !group->entries.contains(now)) {
        showHelp("Go to a place first.");
        return;
    }
    const CatalogEntry &entry = group->entries[now];
    setDone(entry, !isDone(entry));
    showHelp(isDone(entry) ? "Marked as done." : "Not done any more.");
}

void startListAgain() {
    if (tourGroup() == nullptr) {
        showHelp("Go to any place in Places and collectibles first.");
        return;
    }
    tourNow[tourList[0] - 1] = 0;
    showHelp("The next one is the first again.");
}

/* --- Collecting a list without the player ------------------------------------------------------- */

constexpr const char *buttonNames[] = {"Square", "Triangle", "Cross", "Circle", "L1", "Right on the pad", nullptr};
constexpr uint32_t pickUpButtons[] = {buttons::square, buttons::triangle, buttons::cross,
                                      buttons::circle, buttons::l1,       buttons::padRight};
int32_t pickUpButton;
constexpr const char *amountNames[] = {"3 places", "10 places", "The whole list", nullptr};
constexpr int32_t amounts[] = {3, 10, 100'000};
int32_t amount;

enum class Step : uint8_t { Off, Closing, Travel, Arrive, Press, Pause };

struct Collector {
    Step step = Step::Off;
    int32_t frames = 0; /* in this step; those in which the player is in control */
    int32_t tries = 0;
    int32_t visited = 0;
    int32_t missed = 0;
} collector;

void setStep(Step step) {
    collector.step = step;
    collector.frames = 0;
}

/* Whether the things in it lie around and can be picked up. */
bool canCollect(const CatalogGroup &group) {
    constexpr const char *sectionsWithThings[] = {"Collecting", "Collectible Cards", "Loot and Weapons"};
    constexpr const char *others[] = {"Found Vehicles",  "Standout Vehicles", "Shipwrecks",
                                      "Cemeteries",      "Easter Eggs",       "Playlists",
                                      "Meditation Spots"};
    for (const char *name : others) {
        if (sameText(group.name, name)) {
            return false;
        }
    }
    for (const PlaceSection &section : placeSections) {
        bool isIn = false;
        for (const char *name : sectionsWithThings) {
            isIn = isIn || sameText(section.name, name);
        }
        if (isIn && &group >= section.groups.begin() && &group < section.groups.end()) {
            return group.entries.size() > 0 && kindOf(group.entries[0]) == Kind::Item;
        }
    }
    return false;
}

void stopCollecting(const char *why) {
    char text[160];
    TextWriter(text).append(why, " Went to ", collector.visited).append(", could not reach ", collector.missed).append(".");
    showHelp(text);
    log(text);
    collector = {};
}

void leaveScanning(); /* below */

void collectList() {
    const CatalogGroup *const group = tourGroup();
    if (collector.step != Step::Off) {
        stopCollecting("Stopped.");
        return;
    }
    if (group == nullptr) {
        showHelp("Go to any place in Places and collectibles first. Its list is the one that is collected.");
        return;
    }
    if (!canCollect(*group)) {
        showHelp("There is nothing to pick up in this list. Choose one such as Cocaine Flamingos.");
        return;
    }
    if (static_cast<int32_t>(tourNow[tourList[0] - 1]) >= group->entries.size()) {
        showHelp("You are at the end of this list. Choose Start this list over first.");
        return;
    }
    collector = {};
    leaveScanning();
    setStep(Step::Closing);
    showHelp("Close the menu to start. Any button stops it.");
}

/* One metre next to the thing and looking at it, for when it cannot be picked up from where the player landed. */
void stepAside(const Vec3 &spot, int32_t tries) {
    const Vec3 way = tries % 2 == 0 ? Vec3{.x = 1.0F} : Vec3{.y = -1.0F};
    const Player player = Player::current();
    const Vec3 from = {.x = spot.x, .y = spot.y, .z = player.position().z};
    player.setPosition(from + way);
    turnEntityTo(player, way * -1.0F);
}

void collect() {
    constexpr int32_t second = 30;
    constexpr int32_t loading = 2 * second; /* for the thing to appear */
    constexpr int32_t holding = second;
    constexpr int32_t pressing = 2 * second; /* with the time after it */
    constexpr int32_t mostTries = 3;
    constexpr float reach = 15.0F;
    if (collector.step == Step::Off) {
        return;
    }
    const CatalogGroup *const group = tourGroup();
    const Player player = Player::current();
    if (group == nullptr || !player.isAlive()) {
        stopCollecting("Stopped.");
        return;
    }
    if (isMenuOpen()) {
        if (collector.step != Step::Closing) {
            stopCollecting("Stopped.");
        }
        return;
    }
    collector.frames++;
    if (collector.step == Step::Closing) {
        if (collector.frames > second && padInput().held == 0) {
            setStep(Step::Travel);
        }
        return;
    }
    if (padInput().pressed != 0) {
        stopCollecting("Stopped.");
        return;
    }
    if (Player::isTeleporting()) {
        collector.frames = 0;
        return;
    }
    const auto now = static_cast<int32_t>(tourNow[tourList[0] - 1]);
    const Vec3 spot = group->entries.contains(now - 1) ? spotOf(group->entries[now - 1]) : Vec3{};
    switch (collector.step) {
    case Step::Travel:
        if (now >= group->entries.size() || collector.visited + collector.missed >= amounts[amount]) {
            stopCollecting(now >= group->entries.size() ? "The list is done." : "Done.");
        } else if (player.vehicle()) {
            stopCollecting("Get out of the vehicle first.");
        } else {
            goTo(group->entries[now]);
            collector.tries = 0;
            setStep(Step::Arrive);
        }
        break;
    case Step::Arrive:
        if (collector.frames < loading) {
            break;
        }
        if ((player.position() - spot).horizontalLength() > reach) {
            collector.missed++;
            setStep(Step::Pause);
        } else {
            setStep(Step::Press);
        }
        break;
    case Step::Press:
        if (collector.frames <= holding) {
            pretendButtons(pickUpButtons[pickUpButton]);
        } else if (collector.frames > pressing) {
            collector.tries++;
            if (collector.tries < mostTries) {
                stepAside(spot, collector.tries);
                setStep(Step::Press);
            } else {
                collector.visited++;
                setStep(Step::Pause);
            }
        }
        break;
    case Step::Pause:
        if (collector.frames > second) {
            setStep(Step::Travel);
        }
        break;
    case Step::Off:
    case Step::Closing:
        break;
    }
}

void writeTourList(TextWriter &out) {
    const CatalogGroup *const group = tourGroup();
    out.append(group == nullptr ? "None yet" : group->name);
}

void writeTourPlace(TextWriter &out) {
    const CatalogGroup *const group = tourGroup();
    if (group == nullptr) {
        out.append("-");
        return;
    }
    const auto now = static_cast<int32_t>(tourNow[tourList[0] - 1]);
    out.append(now).append(" of ", group->entries.size());
    if (group->entries.contains(now - 1)) {
        out.append(": ", group->entries[now - 1].name);
    }
}

constexpr int32_t scanKinds = 6;
constexpr const char *scanNames[] = {"Landmarks",       "Curiosities", "Sculptures",
                                     "No Flusher Tags", "Billboards",  "Street Art", nullptr};
int32_t scanKind;
uint32_t scanNow[scanKinds]; /* from 1; 0 before the first one */
uint32_t hintAt;             /* the frame for it, or 0 */

const ScanTarget *scanTarget() {
    const List<const ScanTarget> &list = scanLists[scanKind];
    const auto index = static_cast<int32_t>(scanNow[scanKind]) - 1;
    return list.contains(index) ? &list[index] : nullptr;
}

void goToScan() {
    const ScanTarget *const target = scanTarget();
    if (target == nullptr) {
        showHelp("Choose the next one first.");
        return;
    }
    const bool goes = goToTarget(*target);
    if (goes) {
        hintAt = frameNumber() | 1U;
    }
}

/* With `onlyOpen`, never one that is done, whatever the player chose to skip. Returns false when there is no other. */
bool changeScan(int32_t by, bool onlyOpen = false) {
    const int32_t size = scanLists[scanKind].size();
    int32_t next = static_cast<int32_t>(scanNow[scanKind]) + by;
    next = onlyOpen && next < 1 ? 1 : next;
    while ((by != 0 || onlyOpen) && next >= 1 && next <= size) {
        const CatalogEntry *const entry = entryOf(scanLists[scanKind][next - 1]);
        if (entry == nullptr || (!isSkipped(*entry) && !(onlyOpen && isDone(*entry)))) {
            break;
        }
        next += by < 0 ? -1 : 1;
    }
    if (Player::isTeleporting()) {
        showHelp("Still on the way to the last place.");
        return false;
    }
    if (next > size) {
        if (!onlyOpen) {
            showHelp("That was the last one. Choose the previous one to go back.");
        }
        return false;
    }
    scanNow[scanKind] = static_cast<uint32_t>(next < 1 ? 1 : next);
    goToScan();
    return true;
}

void goToNextScan() {
    changeScan(1);
}

void goToPreviousScan() {
    changeScan(-1);
}

void startScansAgain() {
    scanNow[scanKind] = 0;
    showHelp("The next one is the first again.");
}

void writeScan(TextWriter &out) {
    const ScanTarget *const target = scanTarget();
    out.append(static_cast<int32_t>(scanNow[scanKind])).append(" of ", scanLists[scanKind].size());
    if (target != nullptr) {
        out.append(": ", target->name);
    }
}

/* --- Scanning a list with the player's phone ---------------------------------------------------- */

constexpr const char *waitNames[] = {"Wait for my R1", "Go on by itself", nullptr};
int32_t scanWait;

/* The game opens the app while this button is held. The menu learns which one it is from the player. */
constexpr const char *phoneNames[] = {"Learn it from me", "Up", "Right", "Down", "Left", "Touchpad", nullptr};
constexpr uint32_t phoneButtons[] = {0,
                                     buttons::padUp,
                                     buttons::padRight,
                                     buttons::padDown,
                                     buttons::padLeft,
                                     buttons::touchpad};
int32_t phoneButton;

enum class Scan : uint8_t { Off, Closing, Travel, Open, Wait, Turn, Hold, Done };
constexpr const char *scanStepNames[] = {"off", "closing", "travel", "open the phone", "wait", "turn", "hold R1", "done"};

struct Scanner {
    Scan step = Scan::Off;
    float seconds = 0.0F; /* in this step */
    uint64_t clock = 0;   /* of the last frame */
    const CatalogEntry *entry = nullptr;
    bool wasFound = false; /* before the menu came */
    bool isFound = false;
    bool triedAgain = false;
    int32_t look = 0;
    float lookedFor = 0.0F; /* seconds, in this look */
    float aimedFor = 0.0F;  /* of them with the thing in the middle */
    bool opens = false;     /* the phone, or it is up already */
    bool isPhoneUp = false; /* as far as the menu knows: the app stays open on the way to the next place */
    uint32_t heldButton = 0; /* by the player */
    float heldFor = 0.0F;
    uint32_t lastLong = 0; /* the last one held for long */
} scanner;
Aim aim; /* keeps which way the sticks go */

/* For the log only: it is about the same with the phone up. */
float cameraAway() {
    return (cameraPosition() - Player::current().position()).length();
}

void setScan(Scan step) {
    char text[200];
    TextWriter(text)
        .append("scan: ", scanStepNames[static_cast<int32_t>(scanner.step)], " -> ", scanStepNames[static_cast<int32_t>(step)])
        .append(" after ", static_cast<int32_t>(scanner.seconds * 10.0F), " tenths, off by ", aim.degreesOff())
        .append(" degrees, camera away ", static_cast<int32_t>(cameraAway() * 10.0F), " tenths, found ", scanner.isFound ? 1 : 0);
    log(text);
    scanner.step = step;
    scanner.seconds = 0.0F;
    scanner.look = 0;
    scanner.lookedFor = scanner.aimedFor = 0.0F;
}

void leaveScanning() {
    scanner = {};
}

void stopScanning(const char *why) {
    setScan(Scan::Off);
    showHelp(why);
}

void scanList() {
    if (scanner.step != Scan::Off) {
        stopScanning("Scanning stopped.");
        return;
    }
    if (collector.step != Step::Off) {
        stopCollecting("Stopped.");
    }
    scanner = {};
    setScan(Scan::Closing);
    showHelp("Close the menu to start.");
}

/* About the middle of the thing, but not so high that only the sky is seen. */
Vec3 lookAt(const ScanTarget &target) {
    constexpr float standingHeight = 1.0F; /* the middle of a person */
    constexpr float least = 1.2F;
    constexpr float steepest = 0.35F;
    constexpr float sky = 1000.0F;
    const Vec3 player = Player::current().position();
    const float ground = player.z - standingHeight;
    Vec3 place = {.x = target.x, .y = target.y};
    if (isArt(target)) { /* its height is known, and a roof over it does not matter */
        constexpr float low = 0.6F;
        place.z = target.z > ground + low ? target.z : ground + low;
        return place;
    }
    float top = ground;
    if (target.isInside || !surfaceBelow({.x = place.x, .y = place.y, .z = sky}, top)) {
        top = ground;
    }
    const float most = (place - player).horizontalLength() * steepest;
    const float middle = (top - ground) / 2.0F;
    place.z = ground + (middle > most ? most : middle);
    place.z = place.z < ground + least && top > ground - least ? ground + least : place.z;
    return place;
}

void askForScan(const ScanTarget &target) {
    char text[320];
    TextWriter out(text);
    out.append(target.name, phoneButtons[phoneButton] == 0 ? ": hold the phone button to open WAiNK, then press R1 once. "
                                                           : ": press R1 once when WAiNK is open. ");
    out.append("The menu aims and scans. ", target.hint);
    showHelp(text);
}

/* The one that was held for long before R1 is the one that opened the app. */
void learnPhoneButton(const Input &pad, float passed) {
    constexpr float isLong = 0.35F;
    uint32_t held = 0;
    for (const uint32_t button : phoneButtons) {
        held = held == 0 ? pad.held & button : held;
    }
    scanner.heldFor = held != 0 && held == scanner.heldButton ? scanner.heldFor + passed : 0.0F;
    scanner.heldButton = held;
    const bool isLongNow = scanner.heldFor > isLong;
    if (isLongNow && scanner.heldFor - passed <= isLong && held == phoneButtons[phoneButton]) {
        scanner.isPhoneUp = !scanner.isPhoneUp; /* by the player */
    }
    if (isLongNow) {
        scanner.lastLong = held;
    }
    if (pad.isPressed(buttons::r1)) { /* the player sees the app */
        scanner.isPhoneUp = true;
    } else if (pad.isPressed(buttons::circle)) {
        scanner.isPhoneUp = false;
    }
    if (phoneButton != 0 || !pad.isPressed(buttons::r1) || scanner.lastLong == 0) {
        return;
    }
    for (int32_t i = 1; phoneNames[i] != nullptr; i++) {
        if (phoneButtons[i] == scanner.lastLong) {
            phoneButton = i;
            char text[96];
            TextWriter(text).append("scan: the phone button is ", phoneNames[i]);
            log(text);
        }
    }
}

void startAiming(const ScanTarget &target) {
    aim.start(lookAt(target));
    setScan(Scan::Turn);
}

void finishScan() {
    const bool hasRecords = countFinds().all > 0;
    const bool isKnown = hasRecords && scanner.entry != nullptr && hasFind(*scanner.entry);
    const bool isMissed = hasRecords && !scanner.isFound && !scanner.wasFound; /* it does not count twice */
    scanner.isPhoneUp = scanner.isPhoneUp || scanner.isFound;
    if (isMissed && !scanner.triedAgain && phoneButton != 0) { /* the app was closed, or we just closed it */
        scanner.triedAgain = true;
        setScan(Scan::Open);
        return;
    }
    if (isKnown && isMissed && scanWait == 0) {
        showHelp("The game does not count it as scanned. Get it into the picture yourself, or press R1 to try again.");
        setScan(Scan::Wait);
        return;
    }
    if (scanner.entry != nullptr && !isMissed) {
        setDone(*scanner.entry, true);
    }
    showHelp(isMissed && !isKnown
                 ? "The game did not count a new scan. If you have this one already, press Square to mark it as done."
             : isMissed          ? "The game did not count a new scan. Next one in 3 seconds. Open the menu to stay."
             : scanner.isFound ? "Scanned. Next one in 3 seconds. Open the menu to stay."
                               : "Next one in 3 seconds. Press R1 to try this one again, or open the menu to stay.");
    setScan(Scan::Done);
}

void scan() {
    constexpr float settling = 3.0F;
    constexpr float mostTurning = 8.0F;
    constexpr float holdingEach = 3.0F;
    constexpr float longestLook = 6.0F;
    constexpr float lettingGo = 0.3F; /* so that each try is a new press */
    constexpr float openingFor = 0.9F;
    constexpr float opened = 2.5F;
    constexpr float untouched = 5.0F;
    constexpr float longestFrame = 0.1F;
    constexpr float perSecond = 1'000'000.0F;
    constexpr float highers[] = {0.0F, 5.0F * degree, -4.0F * degree}; /* the height of a thing is not known */
    constexpr int32_t looks = sizeof highers / sizeof highers[0];
    if (scanner.step == Scan::Off) {
        return;
    }
    const uint64_t now = clockMicroseconds();
    const float sinceLast = static_cast<float>(now - scanner.clock) / perSecond;
    const float passed = sinceLast < longestFrame ? sinceLast : longestFrame;
    scanner.clock = now;
    const Input &pad = padInput();
    if (!Player::current().isAlive()) {
        stopScanning("Scanning stopped.");
        return;
    }
    if (isMenuOpen()) {
        if (scanner.step >= Scan::Open && scanner.step != Scan::Wait) {
            setScan(Scan::Wait);
        }
        scanner.seconds = 0.0F;
        return;
    }
    if (Player::isTeleporting()) {
        scanner.seconds = 0.0F;
        return;
    }
    scanner.seconds += passed;
    const ScanTarget *const target = scanTarget();
    if (scanner.step == Scan::Closing) {
        if (scanner.seconds > 1.0F && pad.held == 0) {
            markFinds(); /* also what was found without the menu */
            if (!changeScan(0, true)) {
                stopScanning("Everything from here on is done. \"Start over\" goes back to the first one.");
                return;
            }
            hintAt = 0;
            setScan(Scan::Travel);
        }
        return;
    }
    if (target == nullptr) {
        stopScanning("Scanning stopped.");
        return;
    }
    if (scanner.step == Scan::Travel && scanner.entry == nullptr) {
        scanner.entry = entryOf(*target);
        scanner.wasFound = scanner.entry != nullptr && isFound(*scanner.entry);
        scanner.isFound = false;
        scanner.triedAgain = false;
        findsSeen = 0;
    }
    learnPhoneButton(pad, passed);
    if (scanner.step != Scan::Done && !scanner.isFound && !scanner.wasFound && scanner.entry != nullptr &&
        (hasFind(*scanner.entry) ? isFound(*scanner.entry) : findsSeen > 0)) { /* by the menu or by the player */
        scanner.isFound = true;
        finishScan();
        return;
    }
    const bool isDisturbed = (pad.pressed & ~buttons::r1) != 0;
    if (isDisturbed && (scanner.step == Scan::Open || scanner.step == Scan::Turn || scanner.step == Scan::Hold)) {
        showHelp(scanWait == 0 ? "Scanning waits. Press R1 to go on." : "Scanning goes on when you leave the buttons alone.");
        setScan(Scan::Wait);
        return;
    }
    switch (scanner.step) {
    case Scan::Travel: /* arrived; the first message says where the thing is */
        if (pad.isPressed(buttons::r1)) { /* no need to wait for the message */
            startAiming(*target);
        } else if (scanner.seconds > settling) {
            if (phoneButton != 0) {
                setScan(Scan::Open);
            } else {
                askForScan(*target); /* also when it goes on by itself: the button has to be learned once */
                setScan(Scan::Wait);
            }
        }
        break;
    case Scan::Open:
        if (scanner.seconds <= passed) {
            /* The button opens and closes it, so when a scan did not count, the other way is tried. */
            scanner.opens = !scanner.isPhoneUp || scanner.triedAgain;
            scanner.isPhoneUp = !scanner.isPhoneUp || !scanner.opens;
            char text[96];
            TextWriter(text).append(scanner.triedAgain ? "Trying the phone button once more: "
                                    : scanner.opens    ? "Opening WAiNK with this button: "
                                                       : "WAiNK should still be open. Button: ", phoneNames[phoneButton]);
            log(text);
            showHelp(text);
        }
        if (scanner.opens && scanner.seconds < openingFor) {
            pretendButtons(phoneButtons[phoneButton]);
        } else if (scanner.seconds > opened) {
            if (scanWait == 0 && !scanner.triedAgain) {
                askForScan(*target);
                setScan(Scan::Wait);
            } else {
                startAiming(*target);
            }
        }
        break;
    case Scan::Wait:
        if (pad.held != 0 && !pad.isPressed(buttons::r1)) {
            scanner.seconds = 0.0F;
        }
        if (pad.isPressed(buttons::r1)) {
            startAiming(*target);
        } else if (scanWait != 0 && phoneButton != 0 && scanner.seconds > untouched) {
            setScan(Scan::Open);
        }
        break;
    case Scan::Turn:
        if (aim.update(0.0F) || scanner.seconds > mostTurning) {
            setScan(Scan::Hold);
        }
        break;
    case Scan::Hold: {
        const bool isAimed = aim.update(highers[scanner.look]);
        scanner.lookedFor += passed;
        scanner.aimedFor += isAimed ? passed : 0.0F;
        if (scanner.lookedFor > lettingGo) {
            pretendButtons(buttons::r1);
        }
        if (scanner.aimedFor < holdingEach && scanner.lookedFor < longestLook) {
            break;
        }
        char text[96];
        TextWriter(text)
            .append("scan: look ", scanner.look + 1, " had it in the middle for ", static_cast<int32_t>(scanner.aimedFor * 10.0F))
            .append(" of ", static_cast<int32_t>(scanner.lookedFor * 10.0F), " tenths");
        log(text);
        scanner.lookedFor = scanner.aimedFor = 0.0F;
        if (++scanner.look >= looks) {
            finishScan();
        }
        break;
    }
    case Scan::Done:
        if (pad.isPressed(buttons::square) && scanner.entry != nullptr && !isDone(*scanner.entry)) {
            setDone(*scanner.entry, true); /* the game has it, but the menu does not know under which number */
            showHelp("Marked as done. Next one in 3 seconds.");
            scanner.seconds = 0.0F;
        }
        if (pad.isPressed(buttons::r1)) {
            startAiming(*target);
        } else if (scanner.seconds > settling) {
            if (!changeScan(1, true)) {
                stopScanning("That was the last one in this list.");
                break;
            }
            hintAt = 0;
            scanner.entry = nullptr;
            setScan(Scan::Travel);
        }
        break;
    case Scan::Off:
    case Scan::Closing:
        break;
    }
}

/* What to point the phone at, some seconds after the message about where it is. */
void frame() {
    constexpr uint32_t pause = 120;
    watchFinds(markFound);
    updateVisit();
    collect();
    scan();
    if (faced != nullptr && !Player::isTeleporting()) {
        const Player player = Player::current();
        if (!player.vehicle()) {
            turnEntityTo(player, Vec3{.x = faced->x, .y = faced->y} - player.position());
        }
        faced = nullptr;
    }
    if (hintAt == 0) {
        return;
    }
    if (Player::isTeleporting()) {
        hintAt = frameNumber() | 1U;
    } else if (frameNumber() - hintAt > pause) {
        hintAt = 0;
        const ScanTarget *const target = scanTarget();
        if (target != nullptr) {
            char text[320];
            TextWriter(text).append(target->name, ": scan ", target->what, ". ", target->hint);
            showHelp(text);
        }
    }
}

/* --- The pages --------------------------------------------------------------------------------- */

/* These pages stay as they are once they are made, so a search from any of them finds the places below it. */
constexpr int32_t mostSections = 12;
constexpr int32_t mostGroupEntries = 768; /* list52 has 712 */
Page sectionPages[mostSections];
Item sectionItems[mostSections];
Page listPages[mostLists];
Item listItems[mostLists];
Item entryItems[mostGroupEntries];
char listLabels[mostLists][64];

void chooseEntry(const Item &item) {
    goTo(item.context<const CatalogEntry>());
}

void openList(const Page &page) {
    const auto list = static_cast<int32_t>(&page - listPages);
    const CatalogGroup *const group = listAt(list);
    if (group == nullptr) {
        listPages[list].items = {};
        return;
    }
    const int32_t size = group->entries.size() < mostGroupEntries ? group->entries.size() : mostGroupEntries;
    for (int32_t i = 0; i < size; i++) {
        const CatalogEntry &entry = group->entries[i];
        entryItems[i] =
            Action(entry.name, chooseEntry).icon(doneIcon(entry)).needs(needs<Player::teleportNeeds>).with(&entry);
    }
    listPages[list].items = {entryItems, size};
}

const char *aboutMarks(int32_t linked, int32_t all) {
    return linked == 0 ? "The menu does not know the game's records for this list. You get a check mark when the game counts something "
                         "right where you are, or with Mark this place. An eye means that you have been there."
           : linked < all ? "The menu knows the game's records for some of these, and marks those by itself. The others get a check mark "
                            "when the game counts one where you are. An eye means that you have been there."
                          : "The game keeps a record of all of these, so the check marks come by themselves.";
}

void openPlaces(const Page & /*page*/) {
    markFinds();
    int32_t sections = 0;
    int32_t lists = 0;
    for (const PlaceSection &section : placeSections) {
        if (sections == mostSections || lists + section.groups.size() > mostLists) {
            break;
        }
        const int32_t first = lists;
        for (const CatalogGroup &group : section.groups) {
            TextWriter label(listLabels[lists]);
            label.append(group.name, " (");
            if (const int32_t done = countDone(group); done > 0) {
                label.append(done).append(" of ");
            }
            label.append(group.entries.size()).append(")");
            listPages[lists] = {.title = group.name, .opened = openList, .keepsRows = true};
            listItems[lists] = Submenu(listLabels[lists], listPages[lists])
                                   .icon(group.icon)
                                   .about(aboutMarks(countLinked(group), group.entries.size()));
            lists++;
        }
        sectionPages[sections] = {.title = section.name, .items = {&listItems[first], lists - first}};
        sectionItems[sections] = Submenu(section.name, sectionPages[sections]).icon(section.icon);
        sections++;
    }
    collectPlacesPage.items = {sectionItems, sections};
}

void init() {
    collector = {};
    scanner = {};
    aim = {};
    visit = {};
    resetFindWatch();
    dropWrongMarks();
}

constexpr Setting settings[] = {
    {"teleport_arrival", collectArrival, collectArrivalNames, 0},
    {"teleport_scan_kind", scanKind, scanNames, 0},
    {"teleport_scans", scanNow},
    {"teleport_scan_wait", scanWait, waitNames, 0},
    {"teleport_phone_button", phoneButton, phoneNames, 0},
    {"teleport_pick_up_button", pickUpButton, buttonNames, 0},
    {"teleport_collect_amount", amount, amountNames, 0},
    {"teleport_list", tourList},
    {"teleport_list_places", tourNow},
    {"teleport_done", doneBits},
    {"teleport_visited", visitedBits},
    {"teleport_mark_version", markVersion},
    {"teleport_skips", skips, skipNames, 1},
};

void writeFinds(TextWriter &out) {
    const FindCount count = countFinds();
    if (count.all == 0) {
        out.append("No save is loaded");
    } else {
        out.append(count.found, " of ", count.all);
    }
}

constexpr Item collectByItselfItems[] = {
    Info("List", writeTourList).about("The one that you last chose a place in"),
    Action("Start or stop", collectList)
        .about("Goes to each place that is left, holds the pick-up button, and goes on. Any button stops it")
        .needs(needs<Player::teleportNeeds>),
    Choice("Pick-up button", pickUpButton, buttonNames).about("The one the game shows when you stand at one"),
    Choice("How many", amount, amountNames).about("Try 3 first, and save your game before"),
};

constexpr Item tourItems[] = {
    Info("List", writeTourList).about("The one that you last chose a place in, under Places and collectibles"),
    Info("Reached", writeTourPlace),
    Action("Next place", goToNextPlace)
        .about("Pick up or scan what is there, then return for the next; progress is saved")
        .needs(needs<Player::teleportNeeds>),
    Action("This place again", goToPlaceAgain).needs(needs<Player::teleportNeeds>),
    Action("Previous place", goToPreviousPlace).needs(needs<Player::teleportNeeds>),
    Action("Mark this place", markPlace)
        .icon(icons::check)
        .about("Toggles a check mark for items not tracked in the game's records"),
    Choice("Skip", skips, skipNames).about("What Next place leaves out, here and in the phone scans"),
    Action("Start this list over", startListAgain).about("Goes back to its first place. The check marks stay"),
    Submenu("Collect by itself", collectByItselfPage).about("The menu goes from place to place and holds the pick-up button"),
};

constexpr Item scanItems[] = {
    Choice("List", scanKind, scanNames).withoutPosition().about("What the WAiNK app on your phone can scan"),
    Info("Now", writeScan),
    Section("With the menu's help"),
    Action("Scan with my phone", scanList)
        .about("Hold the phone button to open WAiNK, then press R1 once to scan automatically")
        .needs(needs<Player::teleportNeeds, Aim::needs>),
    Choice("After each one", scanWait, waitNames)
        .about("Also opens WAiNK and advances automatically while you leave buttons alone"),
    Choice("Phone button", phoneButton, phoneNames).about("The one that opens WAiNK while you hold it"),
    Section("I scan them myself"),
    Action("Next one", goToNextScan)
        .about("Scan it with your phone, then come back for the next; progress is saved")
        .needs(needs<Player::teleportNeeds>),
    Action("This one again", goToScan).needs(needs<Player::teleportNeeds>),
    Action("Previous one", goToPreviousScan).needs(needs<Player::teleportNeeds>),
    Action("Start over", startScansAgain).about("Goes back to the first one of this list. The check marks stay"),
};

/* How many the game counts, for the kind at this index. */
template <int32_t index> void writeKind(TextWriter &out) {
    const FindCount count = countFinds(findKinds[index].records);
    if (count.all == 0) {
        out.append("-");
    } else {
        out.append(count.found, " of ", count.all);
    }
}

constexpr Item markItems[] = {
    Info("The game counts", writeFinds)
        .about("Checks scans, cards, relics, doubloons, hoops and more in this save")
        .needs(needs<menu::addresses::discoverables>),
    Action("Update the check marks", readFinds)
        .about("Reads the game's records now. The menu also does this when you open the lists")
        .needs(needs<menu::addresses::discoverables>),
    Section("Counted by the game, without places"),
    Info("Cocaine Flamingos", writeKind<0>)
        .about("Game tracks total count only; all marks appear once you have them all"),
    Info("Meteorites", writeKind<1>),
    Info("Street Art", writeKind<2>),
    Info("No Flusher Tags", writeKind<3>),
    Info("Billboards and Murals", writeKind<4>),
    Info("Luxury Watches", writeKind<5>),
    Info("Hats, glasses and masks", writeKind<6>),
    Info("Styling magazines", writeKind<7>),
    Info("Tattoo magazines", writeKind<8>),
    Section("What the marks mean"),
    Info("Check mark", [](TextWriter &out) { out.append("Found"); })
        .icon(icons::check)
        .about("Recorded by the game, counted while nearby, or marked by you"),
    Info("Eye", [](TextWriter &out) { out.append("Visited"); })
        .icon(icons::eye)
        .about("Visited by the menu without confirmed pickup; mark under Go through a list"),
    Section("Start over"),
    Action("Take all marks away", forgetMarks).about("For another save. What the game has on record comes back at once"),
};

constexpr Item collectItems[] = {
    Submenu("Places and collectibles", collectPlacesPage)
        .icon(icons::raceFlag)
        .about("Over 9,000 places in lists. Choose one to go there"),
    Choice("Where to land", collectArrival, collectArrivalNames)
        .about("Best picks the right floor or view; try another mode if it misses"),
    Section("Find everything"),
    Submenu("Go through a list", tourPage)
        .icon(icons::arrowDown)
        .about("One place after the other, in the list that you last chose a place in"),
    Submenu("Phone scans (WAiNK)", scanPage)
        .icon(icons::cctv)
        .about("Landmarks, curiosities, sculptures, tags, billboards and street art"),
    Submenu("Check marks", marksPage)
        .icon(icons::check)
        .about("What you have found, and what the marks in the lists mean"),
    Section("Nearby"),
    Action("25 m ahead", collectGoAhead).about("Also through walls").needs(needs<Player::teleportNeeds>),
    Action("50 m up", collectGoUp).needs(needs<natives::entityMove>),
    Action("To my last vehicle", collectGoToLastVehicle).needs(needs<Player::teleportNeeds, Person::enterNeeds>),
};

} // namespace

void collectGoAhead() {
    constexpr float distance = 25.0F;
    const Player player = Player::current();
    go(alongGround(player.position(), player.forward().horizontal().normalized() * distance) + Vec3{.z = 1.0F},
       Arrival::Exact);
}

void collectGoUp() {
    constexpr float distance = 50.0F;
    const Player player = Player::current();
    const Vehicle vehicle = player.vehicle();
    const Entity moved = vehicle ? Entity(vehicle) : Entity(player);
    moved.setPosition(moved.position() + Vec3{.z = distance});
}

void collectGoToLastVehicle() {
    const Player player = Player::current();
    const Vehicle vehicle = player.lastVehicle();
    if (!vehicle) {
        showHelp("You have not used a vehicle yet, or it is gone.");
    } else if (vehicle.isSeatFree(seats::driver)) {
        player.enter(vehicle);
    } else {
        go(vehicle.position() + Vec3{.z = 2.0F}, Arrival::OnFloor);
    }
}

Page collectPlacesPage = {.title = "Places and collectibles", .opened = openPlaces, .keepsRows = true};
const Page collectByItselfPage = {.title = "Collect by itself", .items = collectByItselfItems, .hasFixedRows = true};
const Page tourPage = {.title = "Go through a list", .items = tourItems, .hasFixedRows = true};
const Page scanPage = {.title = "Phone scans (WAiNK)", .items = scanItems, .hasFixedRows = true};
const Page marksPage = {.title = "Check marks", .items = markItems, .hasFixedRows = true};
const Page collectPage = {.title = "Collectibles", .items = collectItems};

const Item collectArrivalItem = Choice("Where to land", collectArrival, collectArrivalNames)
                                    .about("Best picks the right floor or view; try another mode if it misses");
const Item collectAheadItem = Action("25 m ahead", collectGoAhead).about("Also through walls").needs(needs<Player::teleportNeeds>);
const Item collectUpItem = Action("50 m up", collectGoUp).needs(needs<natives::entityMove>);
const Item collectLastVehicleItem = Action("To my last vehicle", collectGoToLastVehicle).needs(needs<Player::teleportNeeds, Person::enterNeeds>);

const Feature collectFeature = {.settings = settings, .init = init, .frame = frame};
