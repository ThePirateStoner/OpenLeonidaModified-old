#include "teleport/finds.hpp"

using namespace ol;

namespace {

constexpr uint32_t mostBuckets = 0x10000;
constexpr int32_t mostInBucket = 64;

/* The game's hash table: a record is in the bucket of its number modulo the number of buckets. */
struct Table {
    uintptr_t buckets;
    uint32_t count;
};

struct Node {
    uint32_t record;
    uint32_t unknown;
    uintptr_t state;
    uintptr_t next;
};

static_assert(sizeof(Node) == 0x18, "finds must match the game");

Table table() {
    constexpr uintptr_t bucketsAt = 0x48;
    constexpr uintptr_t countAt = 0x50;
    if (!areKnown(needs<menu::addresses::discoverables>)) {
        return {};
    }
    const uintptr_t manager = memory::readPointer(menu::addresses::discoverables.get());
    const uintptr_t buckets = manager != 0 ? memory::readPointer(manager + bucketsAt) : 0;
    const uint32_t count = buckets != 0 ? memory::read<uint32_t>(manager + countAt) : 0;
    return count <= mostBuckets ? Table{.buckets = buckets, .count = count} : Table{};
}

/* Calls `visit` for each in a bucket until it returns true. */
template <typename Visit> void visitBucket(const Table &all, uint32_t bucket, Visit visit) {
    uintptr_t at = memory::readPointer(all.buckets + (bucket * sizeof(uintptr_t)));
    for (int32_t i = 0; at != 0 && i < mostInBucket; i++) {
        const auto node = memory::read<Node>(at);
        if (node.record % all.count != bucket || visit(node)) {
            return;
        }
        at = memory::isReadable(node.next, sizeof(Node)) ? node.next : 0;
    }
}

bool isFound(const Node &node) {
    constexpr uintptr_t stateAt = 0x20;
    constexpr uint8_t found = 5;
    return memory::read<uint8_t>(node.state + stateAt) == found;
}

/* Goes through the whole table again and again, a part in each frame. */
class Watch {
  public:
    void update(void (*found)(uint32_t record)) {
        constexpr uint32_t bucketsEach = 64;
        constexpr int32_t mostAtOnce = 3; /* more come with a save */
        const Table all = table();
        if (all.count == 0 || all.buckets != buckets_ || all.count != count_) {
            restart(all);
            return;
        }
        for (uint32_t i = 0; i < bucketsEach && bucket_ < all.count; i++) {
            visitBucket(all, bucket_++, [&](const Node &node) {
                if (isFound(node)) {
                    see(node.record);
                }
                return false;
            });
        }
        if (bucket_ < all.count) {
            return;
        }
        const bool isPlayed = isReady_ && fresh_ <= mostAtOnce;
        const int32_t fresh = fresh_;
        uint32_t records[mostAtOnce] = {};
        for (int32_t i = 0; i < mostAtOnce; i++) {
            records[i] = freshRecords_[i];
        }
        if (isReady_ && seen_ != known_) { /* something is not found any more: another save */
            restart(all);
            return;
        }
        known_ += fresh_;
        isReady_ = true;
        bucket_ = 0;
        seen_ = fresh_ = 0;
        for (int32_t i = 0; isPlayed && i < fresh; i++) {
            found(records[i]);
        }
    }

    void restart(const Table &all) {
        buckets_ = all.buckets;
        count_ = all.count;
        bucket_ = 0;
        known_ = seen_ = fresh_ = 0;
        isReady_ = false;
        for (uint32_t &record : records_) {
            record = 0;
        }
    }

  private:
    static constexpr uint32_t places = 4096;

    void see(uint32_t record) {
        for (uint32_t i = 0; i < places; i++) {
            uint32_t &place = records_[(record + i) % places];
            if (place == record) {
                seen_++;
                return;
            }
            if (place == 0) {
                constexpr int32_t mostKnown = 3000; /* the game has 1642 */
                if (known_ + fresh_ < mostKnown) {
                    place = record;
                    if (fresh_ < static_cast<int32_t>(sizeof freshRecords_ / sizeof freshRecords_[0])) {
                        freshRecords_[fresh_] = record;
                    }
                    fresh_++;
                }
                return;
            }
        }
    }

    uintptr_t buckets_ = 0;
    uint32_t count_ = 0;
    uint32_t bucket_ = 0;
    int32_t known_ = 0;
    int32_t seen_ = 0; /* of the known ones, in this round */
    int32_t fresh_ = 0;
    bool isReady_ = false;
    uint32_t freshRecords_[3] = {};
    uint32_t records_[places] = {};
};

constinit Watch watch;

/* False when the game has none. */
bool findNode(uint32_t record, Node &found) {
    const Table all = record != 0 ? table() : Table{};
    bool result = false;
    if (all.count != 0) {
        visitBucket(all, record % all.count, [&](const Node &node) {
            result = node.record == record;
            found = result ? node : found;
            return result;
        });
    }
    return result;
}

} // namespace

uint32_t recordOf(const CatalogEntry &entry) {
    int32_t first = 0;
    int32_t end = allFinds.size();
    while (first < end) {
        const int32_t middle = first + ((end - first) / 2);
        const Find &find = allFinds[middle];
        if (find.entry == entry.id) {
            return find.record;
        }
        if (find.entry < entry.id) {
            first = middle + 1;
        } else {
            end = middle;
        }
    }
    return 0;
}

bool isFound(const CatalogEntry &entry) {
    Node node = {};
    return findNode(recordOf(entry), node) && isFound(node);
}

FindCount countFinds(List<const uint32_t> records) {
    FindCount count;
    for (const uint32_t record : records) {
        Node node = {};
        if (findNode(record, node)) {
            count.all++;
            count.found += isFound(node) ? 1 : 0;
        }
    }
    return count;
}

bool hasFind(const CatalogEntry &entry) {
    return recordOf(entry) != 0;
}

FindCount countFinds() {
    const Table all = table();
    FindCount count;
    for (uint32_t bucket = 0; bucket < all.count; bucket++) {
        visitBucket(all, bucket, [&](const Node &node) {
            count.all++;
            count.found += isFound(node) ? 1 : 0;
            return false;
        });
    }
    return count;
}

void watchFinds(void (*found)(uint32_t record)) {
    watch.update(found);
}

void resetFindWatch() {
    watch.restart({});
}

namespace {

Unlock unlock(uint32_t record, bool showsMessage) {
    using Mark = void(uintptr_t state, uint32_t amount, uint32_t showsMessage);
    constexpr uintptr_t markAt = 16 * sizeof(uintptr_t); /* in its class's table of functions */
    constexpr uintptr_t statusAt = 0x20;
    constexpr uint8_t foundBit = 1;
    Node node = {};
    if (!areKnown(needs<unlockNeeds>)) {
        return Unlock::Failed;
    }
    if (!findNode(record, node)) {
        return Unlock::Already;
    }
    if (!memory::isReadable(node.state, statusAt + 1)) {
        return Unlock::Failed;
    }
    if ((memory::read<uint8_t>(node.state + statusAt) & foundBit) != 0) {
        return Unlock::Already;
    }
    /* Only a function that is known to be the right one is called. */
    const uintptr_t functions = memory::readPointer(node.state);
    const auto mark = functions != 0 ? memory::read<uintptr_t>(functions + markAt) : 0; /* readPointer takes no code */
    if (mark == 0) {
        return Unlock::Failed;
    }
    if (mark != menu::addresses::findMark.get() && mark != menu::addresses::findMarkCounted.get()) {
        return Unlock::Skipped;
    }
    reinterpret_cast<Mark *>(mark)(node.state, 1, showsMessage ? 1 : 0);
    return (memory::read<uint8_t>(node.state + statusAt) & foundBit) != 0 ? Unlock::Done : Unlock::Failed;
}

} // namespace

Unlock unlockFind(const CatalogEntry &entry, bool showsMessage) {
    return unlock(recordOf(entry), showsMessage);
}

Unlock unlockRecord(uint32_t record, bool showsMessage) {
    const Unlock result = unlock(record, showsMessage);
    if (result == Unlock::Done) {
        resetFindWatch(); /* or the place where the player stands gets the mark */
    }
    return result;
}
