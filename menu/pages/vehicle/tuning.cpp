#include "vehicle/tuning.hpp"

#include "common/rainbow.hpp"
#include "misc/misc.hpp"
#include "vehicle/customize.hpp"
#include "vehicle/paints.hpp"
#include "vehicle/part_room.hpp"

using namespace ol;

namespace {

constexpr PartSlot performanceSlots[] = {
    PartSlot::Brakes,
    PartSlot::Induction,
    PartSlot::Transmission,
    PartSlot::Boost,
};
constexpr uint32_t bestParts[] = {0xe9c70ed1, 0x03b0dbd7, 0x20d4dd0a, 0x587b20f4};
constexpr int32_t performanceParts = count(performanceSlots);

bool rainbow;
bool trueRgbRainbow;
int32_t rainbowSpeed;
int32_t mirrorAll;

constexpr const char *mirrorNames[] = {"Off", "Silver", "Keep colour", nullptr};
constexpr int32_t silverPaintIndex = 15; /* Silver in paintColours */

VehiclePart bestEngineFor(const Vehicle &vehicle) {
    VehiclePart best;
    const List<const VehiclePart> fitting = vehicle.fittingParts(partRoom);
    for (const VehiclePart &part : fitting) {
        if (part.slot == PartSlot::Engine && part.id != 0) {
            best = part;
        }
    }
    return best;
}

/* Puts a part in a slot, or only takes out what is there when it is 0. */
void fit(const Vehicle &vehicle, PartSlot slot, uint32_t part) {
    if (part != 0) {
        vehicle.fit({.id = part, .slot = slot});
    } else {
        vehicle.takeOff(slot);
    }
}

template <int32_t size>
void fitAll(const Vehicle &vehicle, const PartSlot (&slots)[size], const uint32_t (&parts)[size]) {
    for (int32_t i = 0; i < size; i++) {
        fit(vehicle, slots[i], parts[i]);
    }
}

/* What a customised car gets another one of, when its model has a choice. */
constexpr PartSlot styleSlots[] = {
    PartSlot::BodyKit, PartSlot::FrontBumper, PartSlot::RearBumper, PartSlot::Splitter, PartSlot::Skirts,
    PartSlot::Bonnet,  PartSlot::Grill,       PartSlot::Spoiler,    PartSlot::Diffuser, PartSlot::Exhaust,
    PartSlot::Rims,    PartSlot::Roof,        PartSlot::Mirrors,
};

/* One of the parts for a slot, or an empty part when there is none. */
VehiclePart randomPart(List<const VehiclePart> parts, PartSlot slot) {
    VehiclePart chosen;
    int32_t found = 0;
    for (const VehiclePart &part : parts) {
        if (part.slot == slot && randomBelow(++found) == 0) {
            chosen = part;
        }
    }
    return chosen;
}

/* A vehicle gets its own parts back when the player leaves it for another one. */
class PerformanceKit {
  public:
    void update(const Vehicle &vehicle) {
        const bool isOther = vehicle && vehicle != tuned_;
        if (tuned_.handle() && (!maxPerformance || isOther)) {
            fitAll(tuned_, performanceSlots, normal_);
            fit(tuned_, PartSlot::Engine, normalEngine_);
            tuned_ = {};
        }
        if (maxPerformance && vehicle && !tuned_.handle()) {
            for (int32_t i = 0; i < performanceParts; i++) {
                normal_[i] = vehicle.partIn(performanceSlots[i]).id;
            }
            normalEngine_ = vehicle.partIn(PartSlot::Engine).id;
            fitAll(vehicle, performanceSlots, bestParts);
            if (const VehiclePart engine = bestEngineFor(vehicle)) {
                vehicle.fit(engine);
            }
            tuned_ = vehicle;
        }
    }

  private:
    Vehicle tuned_;
    uint32_t normal_[performanceParts] = {};
    uint32_t normalEngine_ = 0;
};

/* Applies chrome paint to nearby NPC cars and restores their own paint when turned off. */
class MirrorCars {
  public:
    void update(int32_t mode) {
        if (mode == 0) {
            restoreAll();
            lastMode_ = 0;
            return;
        }
        if (mode != lastMode_) {
            restoreAll();
            lastMode_ = mode;
        }
        const Player player = Player::current();
        own_ = player.vehicle();
        last_ = player.lastVehicle();
        silver_ = mode == 1;
        eachNear(EntityKind::Vehicle, 60.0F, visitEntity);
    }

    void reset() {
        count_ = 0;
        next_ = 0;
        lastMode_ = 0;
        own_ = {};
        last_ = {};
        silver_ = false;
    }

  private:
    static constexpr int32_t maxCars = 32;

    static void visitEntity(const Entity &entity);

    struct Saved {
        Vehicle vehicle;
        uint32_t finish[PaintFinish::layers] = {};
        uint32_t colour[PaintColour::layers] = {};
        bool hasColour = false;
    };

    [[nodiscard]] bool has(const Vehicle &car) const {
        for (int32_t i = 0; i < count_; i++) {
            if (saved_[i].vehicle == car) {
                return true;
            }
        }
        return false;
    }

    static void restoreOne(const Saved &entry) {
        if (!entry.vehicle) {
            return;
        }
        fitAll(entry.vehicle, finishLayers, entry.finish);
        if (entry.hasColour) {
            fitAll(entry.vehicle, paintLayers, entry.colour);
        }
    }

    void restoreAll() {
        for (int32_t i = 0; i < count_; i++) {
            restoreOne(saved_[i]);
        }
        count_ = 0;
        next_ = 0;
    }

    void saveAndPaint(const Vehicle &car, bool silver) {
        Saved &slot = count_ < maxCars ? saved_[count_++] : saved_[next_];
        if (count_ == maxCars && slot.vehicle) {
            restoreOne(slot);
        }
        next_ = (next_ + 1) % maxCars;
        slot = {.vehicle = car, .hasColour = silver};
        for (int32_t i = 0; i < PaintFinish::layers; i++) {
            slot.finish[i] = car.partIn(finishLayers[i]).id;
        }
        if (silver) {
            for (int32_t i = 0; i < PaintColour::layers; i++) {
                slot.colour[i] = car.partIn(paintLayers[i]).id;
            }
            fitAll(car, paintLayers, paintColours[silverPaintIndex].parts);
        }
        fitAll(car, finishLayers, paintFinishes[PaintFinish::chrome].parts);
    }

    Saved saved_[maxCars];
    int32_t count_ = 0;
    int32_t next_ = 0;
    int32_t lastMode_ = 0;
    Vehicle own_;
    Vehicle last_;
    bool silver_ = false;
};

MirrorCars mirrorCars;

void MirrorCars::visitEntity(const Entity &entity) {
    const Vehicle car = entity.asVehicle();
    if (!car || car == mirrorCars.own_ || car == mirrorCars.last_ || mirrorCars.has(car)) {
        return;
    }
    mirrorCars.saveAndPaint(car, mirrorCars.silver_);
}

/* Calling vehicle_part_add while stopped with L2 held resets the game's brief shift-into-reverse check. */
bool isShiftingToReverse(const Vehicle &vehicle) {
    if (!vehicle || !padInput().isHeld(buttons::l2)) {
        return false;
    }
    const float forwardSpeed = vehicle.velocity().dot(vehicle.forward());
    return forwardSpeed > -1.5F && forwardSpeed < 2.0F;
}

void showRainbow(const Vehicle &vehicle) {
    constexpr int32_t framesForOne = 60; /* at the lowest speed */
    static uint32_t step;
    if (vehicle && !isShiftingToReverse(vehicle) &&
        frameNumber() % static_cast<uint32_t>(framesForOne / rainbowSpeed) == 0) {
        paintRainbow(vehicle, step++);
    }
}

/* Continuous smooth 24-bit RGB paint by ping-ponging two rare paint presets (Magenta & Hot pink, verified 0/471 NPC
 * cars) using direct vehiclePartAdd (skips partIn scans and vehiclePartRemove so it runs cleanly every frame). */
class TrueRgbRainbow {
  public:
    void update(const Vehicle &vehicle) {
        if (!areKnown(needs<Vehicle::partNeeds, addresses::assetMemory, menu::addresses::paintPresets>)) {
            return;
        }
        if (!trueRgbRainbow) {
            restore();
            return;
        }
        if (!vehicle || !ensurePresets()) {
            suppressMotionBlur = false;
            return;
        }
        suppressMotionBlur = true;
        if (isShiftingToReverse(vehicle)) {
            return;
        }
        applyGloss(vehicle);
        const int32_t slot = ping_ & 1;
        ping_++;
        const uint32_t rgba = nextColor();
        /* Keep both presets synced to the latest colour so switching never lags a frame behind. */
        for (const Slot &presetSlot : presets_) {
            memory::write<uint32_t>(presetSlot.address + primaryOffset, rgba);
            memory::write<uint32_t>(presetSlot.address + secondaryOffset, rgba);
        }
        applyParts(vehicle, paintColours[presets_[slot].paintIndex].parts);
    }

    void reset() {
        suppressMotionBlur = false;
        finishVehicle_ = {};
        hasFinish_ = false;
        restore();
        ping_ = 0;
    }

  private:
    static constexpr uintptr_t primaryOffset = 0x28;
    static constexpr uintptr_t secondaryOffset = 0x5c;
    static constexpr uintptr_t paramsStart = 0x28;
    static constexpr size_t paramsSize = 0x6c; /* 0x28..0x93: pure colors/finish indices, no pointers/hashes */
    static constexpr int32_t magentaIndex = 10;   /* paintColours[10], preset hash 0x33a413d9 */
    static constexpr int32_t hotPinkIndex = 11;   /* paintColours[11], preset hash 0x48fd1864 */
    static constexpr int32_t glossFinishIndex = 0; /* paintFinishes[0]: prevents sheen/pearl finish flicker */

    static void applyParts(const Vehicle &vehicle, const uint32_t (&parts)[PaintColour::layers]) {
        const auto handle = vehicle.handle();
        for (const uint32_t partId : parts) {
            if (partId != 0) {
                natives::vehiclePartAdd.call(handle, partId);
            }
        }
    }

    struct Slot {
        int32_t paintIndex;
        uint32_t hash;
        uintptr_t address = 0;
        uint8_t origParams[paramsSize] = {};
    };

    static uintptr_t findPreset(uint32_t targetHash) {
        const uintptr_t assetMem = memory::read<uintptr_t>(addresses::assetMemory.get());
        const uintptr_t table = memory::readPointer(menu::addresses::paintPresets.get());
        const uintptr_t offsets = table ? memory::readPointer(table + 0x18) : 0;
        const uint32_t count = (assetMem && offsets) ? memory::read<uint32_t>(table + 0x14) : 0;
        if (count == 0 || count > 8192) {
            return 0;
        }
        for (uint32_t i = 0; i < count; i++) {
            const uint32_t off = memory::read<uint32_t>(offsets + (i * sizeof(uint32_t)));
            if (off == 0) {
                continue;
            }
            const uintptr_t entry = assetMem + off;
            if (memory::read<uint32_t>(entry + 0x1c) == targetHash) {
                return entry;
            }
        }
        return 0;
    }

    bool ensurePresets() {
        if (saved_) {
            return true;
        }
        for (Slot &slot : presets_) {
            slot.address = findPreset(slot.hash);
            if (!slot.address) {
                return false;
            }
        }
        for (Slot &slot : presets_) {
            memory::readBytes(slot.address + paramsStart, slot.origParams, paramsSize);
        }
        /* Match Hot pink's material/sheen/clearcoat fields to Magenta's so swapping slots never flickers finish. */
        memory::writeBytes(presets_[1].address + paramsStart, presets_[0].origParams, paramsSize);
        saved_ = true;
        return true;
    }

    void applyGloss(const Vehicle &vehicle) {
        if (hasFinish_ && finishVehicle_ == vehicle) {
            return;
        }
        restoreFinish();
        for (int32_t i = 0; i < PaintFinish::layers; i++) {
            origFinish_[i] = vehicle.partIn(finishLayers[i]).id;
        }
        finishVehicle_ = vehicle;
        hasFinish_ = true;
        fitAll(vehicle, finishLayers, paintFinishes[glossFinishIndex].parts);
    }

    void restoreFinish() {
        if (!hasFinish_) {
            return;
        }
        if (finishVehicle_) {
            fitAll(finishVehicle_, finishLayers, origFinish_);
        }
        finishVehicle_ = {};
        hasFinish_ = false;
    }

    void restore() {
        suppressMotionBlur = false;
        restoreFinish();
        if (!saved_) {
            return;
        }
        for (Slot &slot : presets_) {
            if (slot.address && memory::read<uint32_t>(slot.address + 0x1c) == slot.hash) {
                memory::writeBytes(slot.address + paramsStart, slot.origParams, paramsSize);
            }
            slot.address = 0;
        }
        saved_ = false;
    }

    static uint32_t nextColor() {
        constexpr uint32_t basePartFrames = 180;
        const uint32_t partFrames = basePartFrames / static_cast<uint32_t>(rainbowSpeed > 0 ? rainbowSpeed : 1);
        const auto linearByte = [](float srgb) {
            return static_cast<uint32_t>(srgb * srgb * 255.0F) & 0xffU;
        };
        const uint32_t r = linearByte(::rainbow(0, partFrames));
        const uint32_t g = linearByte(::rainbow(1, partFrames));
        const uint32_t b = linearByte(::rainbow(2, partFrames));
        return r | (g << 8U) | (b << 16U) | 0xff000000U;
    }

    Slot presets_[2] = {
        {.paintIndex = magentaIndex, .hash = 0x33a413d9U},
        {.paintIndex = hotPinkIndex, .hash = 0x48fd1864U},
    };
    Vehicle finishVehicle_;
    uint32_t origFinish_[PaintFinish::layers] = {};
    bool hasFinish_ = false;
    bool saved_ = false;
    uint32_t ping_ = 0;
};

TrueRgbRainbow rgbRainbow;

void frame() {
    constexpr uint32_t kitFrames = 30;
    static PerformanceKit kit;
    const Vehicle vehicle = Player::current().vehicle();
    if (frameNumber() % kitFrames == 0) {
        kit.update(vehicle);
        mirrorCars.update(mirrorAll);
    }
    if (trueRgbRainbow) {
        rgbRainbow.update(vehicle);
    } else {
        rgbRainbow.update({});
        if (rainbow) {
            showRainbow(vehicle);
        }
    }
}

constexpr IntRange speedRange = {.min = 1, .max = 10, .step = 1, .initial = 3};

const Setting settings[] = {
    {"max_performance", maxPerformance, false},
    {"rainbow_paint", rainbow, false},
    {"true_rgb_rainbow", trueRgbRainbow, false},
    {"rainbow_speed", rainbowSpeed, speedRange},
    {"mirror_paint_all", mirrorAll, mirrorNames, 0},
};

/* --- The pages ------------------------------------------------------------------------------- */

template <int32_t size> void paint(const PartSlot (&layers)[size], const uint32_t (&parts)[size]) {
    if (const Vehicle vehicle = Player::current().lastVehicle()) {
        fitAll(vehicle, layers, parts);
    } else {
        showHelp("Get in a vehicle first.");
    }
}

constexpr int32_t mostPaints = 64;
Item colourItems[mostPaints];
Item finishItems[mostPaints];
Page colourPage;
Page finishPage;

void openPages(const Page & /*page*/) {
    int32_t used = 0;
    for (const PaintColour &colour : paintColours) {
        colourItems[used++] =
            Action(colour.name, [](const Item &item) { paint(paintLayers, item.context<PaintColour>().parts); })
                .with(&colour)
                .needs(needs<Vehicle::partNeeds>);
    }
    colourPage = {.title = "Colour", .items = {colourItems, used}};
    used = 0;
    for (const PaintFinish &finish : paintFinishes) {
        finishItems[used++] =
            Action(finish.name, [](const Item &item) { paint(finishLayers, item.context<PaintFinish>().parts); })
                .with(&finish)
                .needs(needs<Vehicle::partNeeds>);
    }
    finishPage = {.title = "Finish", .items = {finishItems, used}};
}

constexpr Item items[] = {
    Section("Colour"),
    Submenu("Colour", colourPage),
    Submenu("Finish", finishPage),
    Submenu("Garage paints", garagePaintPage).about("The paints that the garages of the game offer for your vehicle"),
    Section("Rainbow"),
    Toggle("Rainbow paint", rainbow)
        .needs(needs<Vehicle::partNeeds>)
        .about("Cycles the 12 rainbow paint colours; keeps the last one"),
    Toggle("True RGB Rainbow", trueRgbRainbow)
        .needs(needs<Vehicle::partNeeds, addresses::assetMemory, menu::addresses::paintPresets>)
        .about("Smooth 24-bit RGB colour cycle every frame; restores Magenta and Hot pink on off"),
    Number("Rainbow speed", rainbowSpeed, speedRange),
    Section("Nearby cars"),
    Choice("Mirror paint on all cars", mirrorAll, mirrorNames)
        .needs(needs<Vehicle::partNeeds, nearbyNeeds>)
        .about("Gives NPC cars around you a chrome finish while leaving your own car alone"),
};

} // namespace

bool maxPerformance;

void paintRandomly(const Vehicle &vehicle) {
    fitAll(vehicle, paintLayers, paintColours[randomBelow(paintColours.size())].parts);
}

void customise(const Vehicle &vehicle) {
    const List<const VehiclePart> fitting = vehicle.fittingParts(partRoom);
    for (const PartSlot slot : styleSlots) {
        vehicle.fit(randomPart(fitting, slot));
    }
    fitAll(vehicle, performanceSlots, bestParts);
    if (const VehiclePart engine = bestEngineFor(vehicle)) {
        vehicle.fit(engine);
    }
    paintRandomly(vehicle);
}

void paintRainbow(const Vehicle &vehicle, uint32_t step) {
    fitAll(vehicle, paintLayers, paintColours[static_cast<int32_t>(step % PaintColour::rainbow)].parts);
}

void maxOut(const Vehicle &vehicle) {
    fitAll(vehicle, performanceSlots, bestParts);
    if (const VehiclePart engine = bestEngineFor(vehicle)) {
        vehicle.fit(engine);
    }
    fitAll(vehicle, finishLayers, paintFinishes[PaintFinish::chrome].parts);
}

void maxOutNearby() {
    constexpr float radius = 40.0F; /* metres */
    eachNear(EntityKind::Vehicle, radius, [](const Entity &entity) { maxOut(entity.asVehicle()); });
}

const Feature tuningFeature = {.settings = settings, .init = [] {
    mirrorCars.reset();
    rgbRainbow.reset();
}, .frame = frame};

const Page paintPage = {.title = "Paint", .items = items, .opened = openPages, .hasFixedRows = true};
