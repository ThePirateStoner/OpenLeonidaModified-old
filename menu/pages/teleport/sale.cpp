#include "teleport/find_items.hpp"
#include "teleport/finds.hpp"

using namespace ol;

namespace {

/* Of these the game has one item for many finds. Of the others, one is enough. */
bool areAlike(SaleKind kind) {
    return kind == SaleKind::Meteorite || kind == SaleKind::Doubloon;
}

Inventory inventory() {
    return Player::current().inventory();
}

ItemId itemOf(const FindItem &find) {
    return static_cast<ItemId>(find.item);
}

const FindItem *itemOf(uint32_t record) {
    int32_t first = 0;
    int32_t end = findItems.size();
    while (first < end) {
        const int32_t middle = first + ((end - first) / 2);
        if (findItems[middle].record == record) {
            return &findItems[middle];
        }
        if (findItems[middle].record < record) {
            first = middle + 1;
        } else {
            end = middle;
        }
    }
    return nullptr;
}

/* Asks for some at a time and counts what arrives, as the game takes a request whole or not at all. */
class Giver {
  public:
    [[nodiscard]] bool isOn() const { return static_cast<bool>(task_); }

    void start(SaleKind kind) {
        kind_ = kind;
        next_ = missing_ = arrived_ = short_ = 0;
        item_ = ItemId::None;
        task_ = Scheduler::every({.seconds = 0.25F}, [] { giver.step(); });
    }

    void stop(const char *why) {
        static char text[160];
        task_.cancel();
        TextWriter out(text);
        out.append(why, " Items you got: ", arrived_, ".");
        if (short_ > 0) {
            out.append(" No room for: ", short_, ". Sell some and press again.");
        }
        showHelp(out.text());
    }

    void reset() { task_.cancel(); }

    static Giver &one() { return giver; }

  private:
    static constexpr int32_t mostEach = 25;
    static constexpr int32_t mostWaits = 4;

    void step() {
        if (item_ != ItemId::None) {
            const int32_t came = inventory().amountOf(item_) - had_;
            if (came <= 0 && ++waits_ < mostWaits && isTaken_) {
                return; /* it may still be on its way */
            }
            if (came > 0) {
                arrived_ += came;
                missing_ -= came;
            } else {
                size_ /= 2;
            }
            if (missing_ > 0 && size_ > 0) {
                ask();
                return;
            }
            finishItem();
        }
        if (findNext()) {
            size_ = mostEach;
            ask();
        } else {
            stop("Done.");
        }
    }

    void ask() {
        size_ = size_ < missing_ ? size_ : missing_;
        had_ = inventory().amountOf(item_);
        waits_ = 0;
        isTaken_ = inventory().giveItem(item_, size_);
    }

    void finishItem() {
        const int32_t left = missing_ > 0 ? missing_ : 0;
        short_ += left;
        char text[112];
        TextWriter(text).append("sale: item ", Hex{static_cast<uint32_t>(item_)}, ", carried ", inventory().amountOf(item_),
                                ", no room for ", left);
        log(text);
        item_ = ItemId::None;
    }

    /* The next item that they carry fewer of than they found. */
    bool findNext() {
        while (next_ < findItems.size()) {
            const int32_t index = next_++;
            const FindItem &find = findItems[index];
            if (find.kind != kind_ || isEarlier(index)) {
                continue;
            }
            missing_ = foundOf(index) - inventory().amountOf(itemOf(find));
            if (missing_ > 0) {
                item_ = itemOf(find);
                return true;
            }
        }
        return false;
    }

    static bool isEarlier(int32_t index) {
        for (int32_t i = 0; areAlike(findItems[index].kind) && i < index; i++) {
            if (findItems[i].item == findItems[index].item) {
                return true;
            }
        }
        return false;
    }

    static int32_t foundOf(int32_t index) {
        int32_t found = 0;
        for (int32_t i = index; i < findItems.size(); i++) {
            if (findItems[i].item == findItems[index].item) {
                found += countFinds({&findItems[i].record, 1}).found;
            }
        }
        return found;
    }

    static Giver giver;
    Task task_;
    SaleKind kind_ = SaleKind::Treasure;
    int32_t next_ = 0;
    ItemId item_ = ItemId::None;
    int32_t missing_ = 0; /* of this item */
    int32_t size_ = 0;    /* of a request */
    int32_t had_ = 0;     /* before the last request */
    int32_t waits_ = 0;
    int32_t arrived_ = 0;
    int32_t short_ = 0;
    bool isTaken_ = false;
};

constinit Giver Giver::giver;

} // namespace

ItemGift giveItemOf(uint32_t record) {
    const FindItem *const find = itemOf(record);
    if (!find || !areKnown(needs<saleNeeds>) || (!areAlike(find->kind) && inventory().amountOf(itemOf(*find)) > 0)) {
        return ItemGift::None;
    }
    return inventory().giveItem(itemOf(*find)) ? ItemGift::Given : ItemGift::Refused;
}

void giveSaleItems(SaleKind kind) {
    if (Giver::one().isOn()) {
        Giver::one().stop("Stopped.");
    } else if (countFinds().all == 0) {
        showHelp("The game has no list of finds now. Try again when your save is loaded.");
    } else {
        Giver::one().start(kind);
        showHelp("The items are on their way. Press again to stop.");
    }
}

void resetSaleItems() {
    Giver::one().reset();
}
