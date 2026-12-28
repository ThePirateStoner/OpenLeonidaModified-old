#include "test_menu/test_menu.hpp"

#include "animations/animations.hpp"
#include "misc/misc.hpp"
#include "self/self.hpp"
#include "self/wardrobe.hpp"
#include "teleport/find_rewards.hpp"
#include "teleport/unlock.hpp"
#include "vehicle/customize.hpp"
#include "vehicle/stance.hpp"
#include "vehicle/tuning.hpp"
#include "vehicle/vehicle.hpp"

using namespace ol;

namespace {

template <VehicleModel model> void spawnOne() {
    spawnVehicle(model);
}

void repairNow() {
    if (const Vehicle vehicle = Player::current().lastVehicle()) {
        repairVehicle(vehicle);
        showHelp("Vehicle repaired.");
    } else {
        showHelp("Get in a vehicle first.");
    }
}

void maxOutNow() {
    if (const Vehicle vehicle = Player::current().lastVehicle()) {
        maxOut(vehicle);
        showHelp("Maxed out (including strongest engine) and chromed.");
    } else {
        showHelp("Get in a vehicle first.");
    }
}

constexpr Item items[] = {
    Section("Quick spawn & helpers"),
    Action("Spawn sports car (Comet S2)", spawnOne<VehicleModel::CometS2>)
        .needs(needs<vehicleNeeds>)
        .about("For testing stance, chrome, max performance and favourite parts"),
    Action("Spawn truck ('81 Phantom Custom)", spawnOne<VehicleModel::PhantomCustom81>)
        .needs(needs<vehicleNeeds>)
        .about("For testing Keep trailer attached"),
    Action("Spawn trailer (Fuel)", [] { spawnTrailer(VehicleModel::FuelTrailer); })
        .needs(needs<vehicleNeeds>)
        .about("Spawns a fuel trailer 10 m ahead for towing tests"),
    Action("Spawn FAN-E scooter", spawnOne<VehicleModel::FANE>)
        .needs(needs<vehicleNeeds>)
        .about("For testing E-scooter top speed"),
    Action("Spawn Pumper fire engine", spawnOne<VehicleModel::Pumper>)
        .needs(needs<vehicleNeeds>)
        .about("Nitro should refuse to run on this vehicle"),
    Action("Spawn Wheelchair", spawnOne<VehicleModel::Wheelchair>)
        .needs(needs<vehicleNeeds>)
        .about("Nitro should refuse to run on this vehicle"),
    Action("Repair current vehicle", repairNow).needs(needs<Vehicle::repairNeeds>),
    Action("Max out current vehicle (incl. engine)", maxOutNow)
        .needs(needs<Vehicle::partNeeds>)
        .about("Fits best brakes, turbo, trans, boost, engine and chrome"),

    Section("Test new features (1 by 1)"),
    Submenu("0. True RGB Rainbow paint", paintPage)
        .about("Toggle True RGB Rainbow while driving and adjust Rainbow speed"),
    Submenu("1. Nitro guard (Pumper / Wheelchair)", drivingPage)
        .about("Turn on Nitro, then hold L3 in a Pumper or Wheelchair"),
    Submenu("2. FAN-E top speed (hold R2)", drivingPage)
        .about("Set E-scooter top speed, then hold R2 on a FAN-E"),
    Submenu("3. Invisible alpha 0% recovery", stealthPage)
        .about("Turn on Invisible, drop alpha to 0%, then raise it back up"),
    Submenu("4. Animations stop on 2nd press", animationsPage)
        .about("Play a clip, then pick the same clip again to stop it"),
    Submenu("5. Mirror paint on all cars", paintPage)
        .about("Try Silver / Keep colour, then Off to confirm NPC cars restore"),
    Submenu("6. Stay low (no air suspension)", stancePage)
        .about("Lower Ride height, turn on Stay low, then drive around"),
    Submenu("7. Keep trailer attached", towingPage)
        .about("Attach trailer, toggle Keep trailer attached, hold Circle to release"),
    Submenu("8. Favourite parts (star / unstar)", customizePage)
        .about("Open any part slot and use Star current part at the top"),
    Submenu("9. 90s Beachy Waves tag fix", wardrobePage)
        .about("Open Hair & beard -> Hair styles and check for 90s Beachy Waves"),
    Submenu("10. Hoops, watches & clothes (LP 1.37.1)", unlockPage)
        .about("Check Clothing Finds (14 records), hoops count and Repair button"),
    Action("Run repair (hoops, watches, clothes)", repairFinds)
        .needs(needs<hoopNeeds>)
        .about("Runs Repair hoops, watches and clothes right from here"),
    Submenu("11. Scroll speed (30 vs 60 FPS)", miscPage)
        .about("Toggle 60 FPS and hold D-pad Up/Down to compare scroll speed"),
    Submenu("12. Ordered performance levels", customizePage)
        .about("Open Performance -> Engine / Brakes / Turbo to see (1 / N) ordering"),
    Submenu("13. Instant vehicle spawn", spawnPage)
        .about("Hover any vehicle ~0.5s so it pre-loads, then press Cross"),
    Submenu("14. Playing clip check mark", animationsPage)
        .about("Play a clip and verify it gets a green check mark in Clips"),
    Submenu("15. Auto-finish Repair on switch", unlockPage)
        .about("Run Repair while playing one character, then switch to the other"),

    Section("About this page"),
    Info("Release removal", [](TextWriter &out) { out.append("Delete test_menu"); })
        .about("All normal buttons remain untouched; remove test_menu before release"),
};

} // namespace

const Page testMenuPage = {.title = "Test Menu", .items = items};
