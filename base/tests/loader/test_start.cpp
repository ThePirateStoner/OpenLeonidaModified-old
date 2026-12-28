#include "check.hpp"

#include "ol_loader/start.hpp"

#include <array>
#include <cmath>

using namespace ol::loader;

namespace {

std::array<float, 4> table;
int32_t writes;

bool write(const Process &process, uint64_t address, Bytes bytes) {
    writes++;
    return process.write(address, bytes);
}

bool refuse(const Process & /*process*/, uint64_t /*address*/, Bytes /*bytes*/) {
    return false;
}

void begin() {
    table = {0.76923077F, 0.6666667F, 0.5882353F, 0.5F};
    writes = 0;
}

StartState set(float scale, decltype(&write) with = write) {
    return setScale({}, reinterpret_cast<uint64_t>(table.data()), scale, with);
}

} // namespace

TEST(theScaleComesFromTheSettings) {
    CHECK_EQUAL(wantedScale(""), 2.0F / 3.0F);
    CHECK_EQUAL(wantedScale("fps=1\npicture_resolution=0\n"), 2.0F / 3.0F);
    CHECK_EQUAL(wantedScale("my_picture_resolution=2"), 2.0F / 3.0F);
    CHECK_EQUAL(wantedScale("picture_resolution=9"), 2.0F / 3.0F);
    CHECK_EQUAL(wantedScale("picture_resolution="), 2.0F / 3.0F);
    CHECK_EQUAL(static_cast<int32_t>(wantedScale("fps=1\npicture_resolution=1") * 3840.0F), 2240);
    CHECK_EQUAL(static_cast<int32_t>(wantedScale("fps=1\npicture_resolution=1") * 2160.0F), 1260);
    CHECK_EQUAL(static_cast<int32_t>(wantedScale("picture_resolution=2\nfps=1") * 3840.0F), 1920);
    CHECK_EQUAL(static_cast<int32_t>(wantedScale("picture_resolution=2\nfps=1") * 2160.0F), 1080);
}

TEST(theScaleIsSetOnceAndCanGoBack) {
    begin();
    const float scale = wantedScale("picture_resolution=2");
    CHECK(set(scale) == StartState::Done);
    CHECK_EQUAL(table[1], scale);
    CHECK_EQUAL(table[0], 0.76923077F);
    CHECK_EQUAL(table[2], 0.5882353F);
    CHECK(set(scale) == StartState::Done);
    CHECK_EQUAL(writes, 1);
    CHECK(set(wantedScale("")) == StartState::Done);
    CHECK_EQUAL(table[1], 2.0F / 3.0F);
}

TEST(theGamesOwnScaleNeedsNoWriting) {
    begin();
    CHECK(set(wantedScale("")) == StartState::Done);
    CHECK_EQUAL(writes, 0);
}

TEST(anotherTableIsLeftAlone) {
    begin();
    table[3] = 0.4F;
    CHECK(set(0.5F) == StartState::Refused);
    begin();
    table[1] = 0.9F;
    CHECK(set(0.5F) == StartState::Refused);
    begin();
    table[2] = std::nanf("");
    CHECK(set(0.5F) == StartState::Refused);
    CHECK_EQUAL(writes, 0);
    table = {};
    CHECK(set(0.5F) == StartState::NotYet);
    begin();
    CHECK(set(0.5F, refuse) == StartState::Refused);
}
