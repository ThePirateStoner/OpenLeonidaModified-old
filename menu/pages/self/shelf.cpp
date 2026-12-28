#include "self/shelf.hpp"

#include "common/natural_order.hpp"
#include "self/dresser.hpp"

using namespace ol;

namespace {

bool isTagChar(char ch) {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' ||
           ch == '-' || ch == '/' || ch == ':' || ch == '.';
}

char closingTagFor(char open) {
    switch (open) {
    case '~':
        return '~';
    case '<':
        return '>';
    case '{':
        return '}';
    default:
        return '\0';
    }
}

/* Returns the length of an inline formatting tag starting at `text` (e.g. ~case_lower~, <case_end>, {case_lower}),
 * or 0 when `text` does not start with one. */
size_t tagLength(const char *text, bool &becomesSpace) {
    becomesSpace = false;
    const char close = closingTagFor(text[0]);
    if (close == '\0') {
        return 0;
    }
    size_t i = 1;
    while (text[i] != '\0' && text[i] != close) {
        if (!isTagChar(text[i])) {
            return 0;
        }
        i++;
    }
    if (i <= 1 || text[i] != close) {
        return 0;
    }
    becomesSpace = text[0] == '~' && i == 2 && (text[1] == 'n' || text[1] == 'N');
    return i + 1;
}

const char *stripTags(const char *text, char *out, int32_t capacity) {
    if (!text || capacity <= 0) {
        return nullptr;
    }
    int32_t used = 0;
    bool sawSpace = true; /* also trims leading spaces */
    for (size_t i = 0; text[i] != '\0';) {
        bool becomesSpace = false;
        if (const size_t skip = tagLength(&text[i], becomesSpace); skip > 0) {
            i += skip;
            if (becomesSpace && !sawSpace && used + 1 < capacity) {
                out[used++] = ' ';
                sawSpace = true;
            }
            continue;
        }
        const char ch = text[i++];
        if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r') {
            if (!sawSpace && used + 1 < capacity) {
                out[used++] = ' ';
                sawSpace = true;
            }
            continue;
        }
        if (used + 1 < capacity) {
            out[used++] = ch;
            sawSpace = false;
        }
    }
    while (used > 0 && out[used - 1] == ' ') {
        used--;
    }
    out[used] = '\0';
    return used > 0 ? out : nullptr;
}

} // namespace

Shelf shelf;

const char *Shelf::keep(const char *text) {
    const auto size = static_cast<int32_t>(textLength(text)) + 1;
    if (size > textRoom - textSize_) {
        return nullptr;
    }
    char *const copy = &texts_[textSize_];
    __builtin_memcpy(copy, text, static_cast<size_t>(size));
    textSize_ += size;
    return copy;
}

/* The same name has the same copy. */
const char *Shelf::keepOnce(const char *name) {
    for (int32_t at = 0; at < textSize_; at += static_cast<int32_t>(textLength(&texts_[at])) + 1) {
        if (sameText(&texts_[at], name)) {
            return &texts_[at];
        }
    }
    return keep(name);
}

void Shelf::fill(Pieces pieces) {
    const char **const names = colours_; /* until the colours get there */
    int32_t size = 0;
    textSize_ = 0;
    for (const ClothesPiece &found : pieces) {
        const ClothesPiece piece = found;
        char cleaned[256];
        const char *text = stripTags(nameOf(piece), cleaned, count(cleaned));
        const char *name = text ? keepOnce(text) : nullptr;
        if (!name) {
            continue;
        }
        int32_t place = size++;
        for (; place > 0 && names[place - 1] != name && comesBefore(name, names[place - 1]); place--) {
            pieces_[place] = pieces_[place - 1];
            names[place] = names[place - 1];
        }
        pieces_[place] = piece;
        names[place] = name;
    }

    garments_.clear();
    for (int32_t i = 0; i < size; i++) {
        if (i > 0 && names[i] == names[i - 1]) {
            if (garments_.size() > 0) {
                garments_[garments_.size() - 1].count++;
            }
        } else if (!garments_.add({.name = names[i], .first = i, .count = 1, .chosen = 0})) {
            break;
        }
    }
    nameColours();
}

void Shelf::nameColours() {
    int32_t place = 0;
    for (const Garment &garment : garments_) {
        for (int32_t i = 0; i < garment.count; i++) {
            char cleaned[256];
            const char *colour = stripTags(colourOf(pieces_[garment.first + i]), cleaned, count(cleaned));
            const char *copy = colour ? keepOnce(colour) : nullptr;
            colours_[place++] = copy ? copy : "";
        }
        colours_[place++] = nullptr;
    }
}

/* The colours can be picked in place, and Cross puts it on. */
Item Shelf::rowOf(Garment &garment) const {
    const auto index = static_cast<int32_t>(&garment - garments_.begin());
    const char *const *colours = &colours_[garment.first + index];
    const Item row = garment.count > 1 ? Item(Choice(garment.name, garment.chosen, colours).onConfirm(choose))
                                       : Item(Action(garment.name, choose));
    return row.with(&garment).onChange(changeColour).needs(needs<Clothes::needs>);
}

List<const Item> Shelf::rows(ClothesSlot emptied) {
    emptied_ = emptied;
    writeRows(true);
    return {items_, garments_.size() + (emptied != ClothesSlot::None ? 1 : 0)};
}

/* Marks what the player wears, and shows its colour first. */
void Shelf::writeRows(bool showsWorn) {
    int32_t used = 0;
    if (emptied_ != ClothesSlot::None) {
        const Item none = Action("None", [] {
                              dresser.takeOff(shelf.emptied_);
                              shelf.writeRows(false);
                          }).needs(needs<Clothes::needs>);
        items_[used++] = dresser.pieceIn(emptied_) ? none : none.icon(icons::check, colors::green);
    }
    ClothesPiece worn;
    for (Garment &garment : garments_) {
        bool isWorn = false;
        for (int32_t i = 0; i < garment.count; i++) {
            const ClothesPiece &piece = pieces_[garment.first + i];
            if (piece.slot != worn.slot) {
                worn = dresser.pieceIn(piece.slot);
                worn.slot = piece.slot;
            }
            if (piece == worn) {
                isWorn = true;
                garment.chosen = showsWorn ? i : garment.chosen;
            }
        }
        Item row = rowOf(garment);
        if (isWorn) {
            row = row.icon(icons::check, colors::green);
        }
        if (isWorn && canBeTakenOff(worn)) {
            row = row.about("Cross takes it off again");
        }
        items_[used++] = row;
    }
}

bool Shelf::canBeTakenOff(const ClothesPiece &piece) const {
    return piece.slot == emptied_ || tattooAreaOf(piece) != TattooArea::None;
}

/* Puts it on, or takes it off when the player wears it already. */
void Shelf::choose(const Item &item) {
    const auto &garment = item.context<Garment>();
    const ClothesPiece &chosen = shelf.chosenOf(garment);
    if (dresser.pieceIn(chosen.slot) == chosen && shelf.canBeTakenOff(chosen)) {
        dresser.takeOff(chosen.slot);
        shelf.writeRows(false);
    } else {
        putOn(garment);
    }
}

void Shelf::putOn(const Garment &garment) {
    const ClothesPiece &chosen = shelf.chosenOf(garment);
    dresser.putOn(chosen);
    char cleaned[256];
    if (const char *colour = stripTags(colourOf(chosen), cleaned, count(cleaned))) {
        showHelp(colour);
    }
    shelf.writeRows(false);
}

/* What the player wears changes at once. For the others, this only tells the colour. */
void Shelf::changeColour(const Item &item) {
    const auto &garment = item.context<Garment>();
    const ClothesPiece &chosen = shelf.chosenOf(garment);
    const ClothesPiece worn = dresser.pieceIn(chosen.slot);
    for (int32_t i = 0; i < garment.count; i++) {
        if (worn && shelf.pieces_[garment.first + i] == worn) {
            putOn(garment);
            return;
        }
    }
    char cleaned[256];
    if (const char *colour = stripTags(colourOf(chosen), cleaned, count(cleaned))) {
        showHelp(colour);
    }
}

List<const Item> Shelf::rowsToTakeOff() {
    int32_t used = 0;
    for (const Garment &garment : garments_) {
        items_[used++] = Action(garment.name, takeOff).with(&garment).needs(needs<Clothes::needs>);
    }
    return {items_, used};
}

void Shelf::takeOff(const Item &item) {
    const auto &garment = item.context<Garment>();
    for (int32_t i = 0; i < garment.count; i++) {
        dresser.takeOff(shelf.pieces_[garment.first + i].slot);
    }
}
