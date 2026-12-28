#pragma once

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace ns::game {

struct BatonSettings {
    float takedownSeconds = 1.0f;
    float reach = 0.0f;         // between the middles of the two bodies
    float behindDegrees = 0.0f; // how wide behind the guard counts, full angle
    float aimDegrees = 0.0f;    // the guard this near the middle of the view, to either side
    float swingSeconds = 0.1f;  // before the next swing at nothing
};

struct DartSettings {
    float sleepSeconds = 0.0f; // from the hit until the guard drops
    float range = 0.0f;
    float cooldownSeconds = 0.0f;
    float lampHitRadius = 0.0f; // how near a lamp a dart must pass to break it
};

struct LockpickSettings {
    std::vector<float> pickSecondsByTier; // one for each lock tier, 1 first
    float sealedMultiplier = 1.0f;        // for a door a lockdown has sealed (D-039)
};

struct CoinSettings {
    float throwSpeed = 0.0f;
    float cooldownSeconds = 0.0f;
    float lifetimeSeconds = 0.0f; // a coin that never lands is forgotten
};

struct SmokeSettings {
    float throwSpeed = 0.0f;
    float cooldownSeconds = 0.0f;
    float lifetimeSeconds = 0.0f; // a bomb that never lands is forgotten
    float radius = 0.0f;          // of the cloud
    float seconds = 0.0f;         // that the cloud lasts
    float riseMetres = 0.0f;      // of its middle above where the bomb burst
    float blockMetres = 0.0f;     // a line this far through it cannot be seen along
};

struct JammerSettings {
    float radius = 0.0f;
    float seconds = 0.0f;
    float cooldownSeconds = 0.0f;
};

// A grenade that leaves a cloud of gas. Whoever it reaches falls asleep; the player is immune.
struct GasSettings {
    float throwSpeed = 0.0f;
    float cooldownSeconds = 0.0f;
    float lifetimeSeconds = 0.0f; // a grenade that never lands is forgotten
    float radius = 0.0f;          // of the cloud
    float seconds = 0.0f;         // that the gas goes on working
    float sleepSeconds = 0.0f;    // from breathing it until the guard drops
    float riseMetres = 0.0f;      // of the cloud's middle above where the grenade burst
};

struct GrappleSettings {
    float range = 0.0f;           // from the eye to the anchor
    float aimDegrees = 0.0f;      // the anchor this near the middle of the view
    float pullSpeed = 0.0f;       // metres per second
    float cooldownSeconds = 0.0f;
    float clearance = 0.0f;       // above the higher end of the pull
};

// Contents of data/gadgets.json.
struct GadgetSettings {
    BatonSettings baton;
    DartSettings dart;
    LockpickSettings lockpick;
    CoinSettings coin;
    SmokeSettings smoke;
    JammerSettings jammer;
    GasSettings gas;
    GrappleSettings grapple;
};

// Throws core::ConfigError for missing or unusable fields.
GadgetSettings parseGadgetSettings(const nlohmann::json& json, const std::string& fileName,
                                   std::vector<std::string>& warnings);

// How long a lock takes to pick. tier is 1 for the easiest.
float pickSeconds(const LockpickSettings& settings, int tier, bool sealed);

} // namespace ns::game
