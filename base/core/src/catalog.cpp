#include "ol/catalog.hpp"
#include "ol/icons.hpp"
#include "ol/input.hpp"

namespace ol {

namespace {

/* One catalog is open at a time, so all of them share these. */
const Catalog *current;
const CatalogGroup *currentGroup;
Item groupItems[Catalog::mostGroups + 1 + Catalog::mostExtra]; /* with the items above them */
char groupLabels[Catalog::mostGroups][64];
Page groupPages[Catalog::mostGroups];
Item entryItems[Catalog::mostEntries];
char gameNames[4096]; /* one after the other */
size_t gameNamesLength;

Texture pictureOf(const Item &item) {
    return item.context<CatalogEntry>().picture;
}

int32_t cardStatsOf(const Item &item, CardStat *out, int32_t most) {
    return current && current->cardStats ? current->cardStats(item.context<CatalogEntry>(), out, most) : 0;
}

void choose(const Item &item) {
    current->choose(item.context<CatalogEntry>());
}

/* The items of a group, without the entries there is no room for. */
List<const Item> itemsOf(const CatalogGroup &group) {
    return {entryItems, clamp(group.entries.size(), 0, Catalog::mostEntries)};
}

/* What stands in brackets at the end of a name, with the space before it. */
const char *noteOf(const char *name) {
    while (*name != '\0' && (name[0] != ' ' || name[1] != '(')) {
        name++;
    }
    return name;
}

/* Copied when it comes from the game, which may move its texts. */
const char *nameOf(const CatalogEntry &entry) {
    const char *const name = current->gameNameOf ? current->gameNameOf(entry) : nullptr;
    constexpr size_t longest = 64;
    if (!name || gameNamesLength + longest > sizeof gameNames) {
        return entry.name;
    }
    TextWriter copy(&gameNames[gameNamesLength], longest);
    copy.append(name, noteOf(entry.name));
    gameNamesLength += copy.length() + 1;
    return copy.text();
}

void writeEntries(const CatalogGroup &group) {
    currentGroup = &group;
    gameNamesLength = 0;
    for (int32_t i = 0; i < itemsOf(group).size(); i++) {
        const CatalogEntry &entry = group.entries[i];
        const Item row = Action(nameOf(entry), choose).with(&entry).needs(current->needs);
        entryItems[i] = current->isMarked && current->isMarked(entry) ? row.icon(icons::check, colors::green) : row;
    }
}

void openGroupPage(const Page &page) {
    writeEntries(current->groups[static_cast<int32_t>(&page - groupPages)]);
}

} // namespace

void Catalog::openGroup(Page &page, int32_t group) const {
    current = this;
    page.items = itemsOf(groups[group]);
    page.picture = pictureOf;
    page.cardStats = cardStats ? cardStatsOf : nullptr;
    writeEntries(groups[group]);
}

void Catalog::refresh() const {
    if (current == this && currentGroup) {
        writeEntries(*currentGroup);
    }
}

const CatalogEntry *selectedCatalogEntry() {
    const Item *item = selectedItem();
    if (!item || item < entryItems || item >= entryItems + Catalog::mostEntries) {
        return nullptr;
    }
    return &item->context<CatalogEntry>();
}

void Catalog::open(Page &page) const {
    current = this;
    int32_t used = 0;
    if (above) {
        groupItems[used++] = *above;
    }
    for (int32_t i = 0; i < extra.size() && i < Catalog::mostExtra; i++) {
        groupItems[used++] = extra[i];
    }
    for (int32_t i = 0; i < groups.size() && i < mostGroups; i++) {
        const CatalogGroup &group = groups[i];
        TextWriter(groupLabels[i]).append(group.name, " (", group.entries.size(), ")");
        groupPages[i] = {
            .title = group.name,
            .items = itemsOf(group),
            .opened = openGroupPage,
            .picture = pictureOf,
            .cardStats = cardStats ? cardStatsOf : nullptr,
            .keepsRows = true,
        };
        groupItems[used++] = Submenu(groupLabels[i], groupPages[i]).icon(group.icon);
    }
    page.items = {groupItems, used};
}

} // namespace ol
