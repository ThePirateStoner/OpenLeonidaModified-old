#include "misc/look_back.hpp"

using namespace ol;

bool lookAtSelfCam;

namespace {

/* A camera of the game's scripts, which shows the world instead of the normal one. */
class LookAtSelfCamera {
  public:
    bool create() {
        constexpr uint32_t scripted = 0x19286a9;
        if (!menu::natives::cameraCreate.isKnown()) {
            return false;
        }
        number_ = menu::natives::cameraCreate.call<int32_t>(scripted, 0);
        return true;
    }

    void show() const {
        menu::natives::cameraActivate.call(number_, true);
        render(true);
    }

    void destroy() const {
        render(false);
        menu::natives::cameraDestroy.call(number_, 1);
    }

    void setPosition(const Vec3 &position) const { menu::natives::cameraSetPosition.call(number_, position, 0); }

    void lookAt(const Player &player, float above) const {
        menu::natives::cameraLookAt.call(number_, player, Vec3{.z = above}, true);
    }

  private:
    static void render(bool on) { menu::natives::cameraRender.call(on, 0, 0, true, 0, 0); }

    int32_t number_ = 0;
};

/* Between -1 and 1. */
float tilt(int32_t stick) {
    constexpr int32_t deadZone = 12;
    constexpr float most = 127.0F;
    return stick > deadZone || stick < -deadZone ? static_cast<float>(stick) / most : 0.0F;
}

class LookAtSelfView {
  public:
    void update(bool wanted) {
        if (!wanted) {
            close();
            return;
        }
        const Player player = Player::current();
        if (!player) {
            close();
            return;
        }
        if (!isOpen_) {
            open(player);
        }
        if (!isOpen_) {
            return;
        }
        stayAwake();
        admire(player);
    }

    void close() {
        if (!isOpen_) {
            return;
        }
        camera_.destroy();
        if (frozen_.handle()) {
            frozen_.setFrozen(false);
            frozen_ = {};
        }
        isOpen_ = false;
    }

  private:
    void open(const Player &player) {
        if (!camera_.create()) {
            return;
        }
        yaw_ = freeSideOf(player);
        zoom_ = 0.0F;
        player.setFrozen(true);
        frozen_ = player;
        isOpen_ = true;
        admire(player);
        camera_.show();
    }

    /* The game shows its own idle camera when nobody touches the controller for half a minute. */
    static void stayAwake() {
        constexpr uint32_t every = 300; /* frames */
        constexpr Stick aBit = {.x = 60};
        constexpr Stick back = {.x = -60};
        const uint32_t frame = frameNumber() % every;
        if (frame < 2) {
            pretendRightStick(frame == 0 ? aBit : back);
        }
    }

    static Vec3 sideOf(float yaw) { return {.x = -sin(yaw), .y = cos(yaw)}; }

    /* Metres from the middle of the player to a camera on this side, before something is in the way. */
    static float roomBehindCamera(const Player &player, float yaw) {
        constexpr float beforeWall = 0.2F;
        const Vec3 middle = player.position();
        RayEnd end;
        if (!castRay(middle, middle + (sideOf(yaw) * farthest), RayKind::World, player, end) || !end.hit) {
            return farthest;
        }
        return end.position.distance(middle) - beforeWall;
    }

    /* The front of the player, or else the nearest side without a wall. */
    static float freeSideOf(const Player &player) {
        constexpr int32_t sides = 8;
        const Vec3 forward = player.forward();
        const float front = headingOf(forward.x, forward.y);
        for (int32_t i = 0; i < sides; i++) {
            const auto steps = static_cast<float>(i % 2 == 0 ? i / 2 : -(i + 1) / 2);
            const float yaw = withinTurn(front + (steps * (fullTurn / sides)));
            if (roomBehindCamera(player, yaw) >= farthest) {
                return yaw;
            }
        }
        return front;
    }

    /* From the whole body to only the face. */
    void admire(const Player &player) {
        constexpr float faceHeight = 0.65F;          /* metres above the middle of the player */
        constexpr float turnSpeed = 150.0F * degree; /* per second */
        const Input &input = padInput();
        yaw_ = withinTurn(yaw_ + (tilt(input.rightStick.x) * turnSpeed * frameSeconds()));
        zoom_ = clamp(zoom_ - (tilt(input.rightStick.y) * frameSeconds()), 0.0F, 1.0F);

        const float wanted = farthest + ((nearest - farthest) * zoom_);
        const float radius = clamp(roomBehindCamera(player, yaw_), nearest, wanted);
        const float height = faceHeight * zoom_;
        camera_.setPosition(player.position() + (sideOf(yaw_) * radius) + Vec3{.z = height});
        camera_.lookAt(player, height);
    }

    static constexpr float farthest = 2.6F; /* metres from the player */
    static constexpr float nearest = 0.7F;

    LookAtSelfCamera camera_;
    float yaw_ = 0.0F;
    float zoom_ = 0.0F;
    Player frozen_;
    bool isOpen_ = false;
};

LookAtSelfView view;

constexpr Events events = {
    .playEnded = [] { view.close(); },
};

} // namespace

void stopLookAtSelf() {
    lookAtSelfCam = false;
    view.close();
}

const Feature lookBackFeature = {
    .init = [] { stopLookAtSelf(); },
    .frame = [] { view.update(lookAtSelfCam); },
    .events = &events,
};
