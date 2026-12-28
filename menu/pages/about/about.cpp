#include "about/about.hpp"

#include "ol_build.hpp"

using namespace ol;

namespace {

constexpr Item items[] = {
    Info(version::menuName, [](TextWriter &out) { out.append(version::menu); }),
    Info("Build ID", [](TextWriter &out) { out.append(version::build); }),
    Info("Base", [](TextWriter &out) { out.append(version::base); }),
    Info("Game", [](TextWriter &out) { out.append(gameVersion()); }),
    Info("Modified by", [](TextWriter &out) { out.append("ThePirateStoner"); }),
    Info("Credits", [](TextWriter &out) { out.append("OpenLeonidaMenu, VI-Emotes, LeonidaPro"); }),
    Info("License", [](TextWriter &out) { out.append("MIT"); }),
};

} // namespace

const Page aboutPage = {
    .title = "About",
    .items = items,
    .note = [](TextWriter &out) { out.append("v", version::menu); },
};
