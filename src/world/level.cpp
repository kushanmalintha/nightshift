#include "world/level.h"

#include "core/json_reader.h"
#include "core/png.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <set>
#include <utility>

namespace ns::world {
namespace {

constexpr double maxCoordinate = 10000.0;
const glm::vec3 lockerSize{0.9f, 2.0f, 0.6f}; // width, height, depth, facing along Z
constexpr float highestRise = 0.3f;  // a taller step could not be walked up
constexpr float rampRise = 0.05f;    // a ramp is made of steps this shallow
constexpr float stepOverlap = 0.05f; // so that no gap shows between two steps

glm::vec3 readVec3(core::JsonObject& object, const char* key, double min, double max) {
    const auto v = object.vec3(key, min, max);
    return {v[0], v[1], v[2]};
}

glm::vec3 readPosition(core::JsonObject& object) {
    return readVec3(object, "pos", -maxCoordinate, maxCoordinate);
}

float readFloat(core::JsonObject& object, const char* key, double min, double max) {
    return static_cast<float>(object.number(key, min, max));
}

class Loader {
public:
    Loader(const std::string& fileName, std::vector<std::string>& warnings)
        : file_(fileName), warnings_(warnings) {}

    std::string readId(core::JsonObject& object) {
        std::string id = object.string("id");
        if (!ids_.insert(id).second) {
            fail(std::format("duplicate id \"{}\"", id));
        }
        return id;
    }

    void readGeometry(core::JsonObject& item, Level& level) {
        const std::string id = readId(item);
        const std::string type = item.string("type");
        if (type == "stairs" || type == "ramp") {
            readFlight(item, level, id, type == "ramp");
            return;
        }
        if (type != "box") {
            fail(std::format("{}: unknown geometry type \"{}\"", id, type));
        }

        Box box;
        box.id = id;
        box.center = readPosition(item);
        box.size = readVec3(item, "size", 0.01, maxCoordinate);
        box.material = readMaterial(id, item.string("material"));
        item.ignore({"floor"});
        item.finish();
        level.boxes.push_back(std::move(box));
    }

    // Stairs, or a ramp as very shallow stairs: boxes climbing from "from" to "to" along X
    // or Z. Each is just thick enough to overlap the next, so there is room underneath.
    void readFlight(core::JsonObject& item, Level& level, const std::string& id, bool ramp) {
        const glm::vec3 from = readVec3(item, "from", -maxCoordinate, maxCoordinate);
        const glm::vec3 to = readVec3(item, "to", -maxCoordinate, maxCoordinate);
        const float width = readFloat(item, "width", 0.5, 100.0);
        const Material material = readMaterial(id, item.string("material"));
        const float climb = to.y - from.y;
        const bool alongX = std::abs(to.z - from.z) < 1e-3f;
        const float run = alongX ? to.x - from.x : to.z - from.z;
        if (climb <= 0.0f) {
            fail(std::format("{}: \"to\" must be higher than \"from\"", id));
        }
        if ((!alongX && std::abs(to.x - from.x) >= 1e-3f) || std::abs(run) < 0.1f) {
            fail(std::format("{}: must run along X or along Z", id));
        }
        const int steps = ramp ? static_cast<int>(std::ceil(climb / rampRise))
                               : item.integer("steps", 1, 1000);
        item.ignore({"floor"});
        item.finish();
        const float rise = climb / static_cast<float>(steps);
        if (rise > highestRise + 1e-3f) {
            fail(std::format("{}: steps of {:.2f} m are too high to walk up", id, rise));
        }
        const float tread = run / static_cast<float>(steps);
        for (int i = 0; i < steps; ++i) {
            const float along = (static_cast<float>(i) + 0.5f) * tread;
            const float top = from.y + rise * static_cast<float>(i + 1);
            const float thick = rise + stepOverlap;
            Box box;
            box.id = std::format("{}.{}", id, i);
            box.center = {from.x + (alongX ? along : 0.0f), top - thick * 0.5f,
                          from.z + (alongX ? 0.0f : along)};
            box.size = {alongX ? std::abs(tread) : width, thick,
                        alongX ? width : std::abs(tread)};
            box.material = material;
            level.boxes.push_back(std::move(box));
        }
    }

    Door readDoor(core::JsonObject& item) {
        Door door;
        door.id = readId(item);
        door.center = readPosition(item);
        door.size = readVec3(item, "size", 0.01, maxCoordinate);
        door.locked = item.boolean("locked");
        if (item.has("lockTier")) {
            door.lockTier = item.integer("lockTier", 1, 3);
        }
        if (item.has("keycard")) {
            door.keycard = item.string("keycard");
        }
        item.finish();
        return door;
    }

    void readProp(core::JsonObject& item, Level& level) {
        const std::string id = readId(item);
        const std::string type = item.string("type");
        if (type != "locker") {
            warnings_.push_back(
                std::format("{}: {}: props of type \"{}\" are not supported yet, skipped", file_,
                            id, type));
            return;
        }
        Locker locker;
        locker.id = id;
        locker.position = readPosition(item);
        locker.size = lockerSize;
        float degrees = 0.0f;
        if (item.has("rotationDegrees")) {
            degrees = readFloat(item, "rotationDegrees", -360.0, 360.0);
        }
        if (std::abs(std::remainder(degrees, 180.0f)) > 45.0f) {
            std::swap(locker.size.x, locker.size.z); // boxes only turn in quarter steps
        }
        if (item.has("canHideBody")) {
            locker.canHideBody = item.boolean("canHideBody");
        }
        item.finish();
        level.boxes.push_back({id, locker.position + glm::vec3(0.0f, locker.size.y * 0.5f, 0.0f),
                               locker.size, Material::Metal});
        level.lockers.push_back(std::move(locker));
    }

    // Doors, cameras and lasers must be read first, so that "target" can be resolved.
    void readTerminal(core::JsonObject& item, Level& level) {
        Terminal terminal;
        terminal.id = readId(item);
        terminal.position = readPosition(item);
        const std::string action = item.string("action");
        const std::string target = item.string("target");
        if (action == "openDoor") {
            terminal.door = indexOf(level.doors, target, terminal.id, "door");
        } else if (action == "disableCamera") {
            terminal.action = TerminalAction::DisableCamera;
            terminal.camera = indexOf(level.cameras, target, terminal.id, "camera");
        } else if (action == "disableLaser") {
            terminal.action = TerminalAction::DisableLaser;
            terminal.laser = indexOf(level.lasers, target, terminal.id, "laser");
        } else {
            fail(std::format("{}: unknown action \"{}\"", terminal.id, action));
        }
        terminal.hackSeconds = readFloat(item, "hackSeconds", 0.1, 600.0);
        item.finish();
        level.terminals.push_back(std::move(terminal));
    }

    Light readLight(core::JsonObject& item) {
        Light light;
        light.id = readId(item);
        const std::string type = item.string("type");
        if (type == "spot") {
            light.type = LightType::Spot;
            const glm::vec3 direction = readVec3(item, "dir", -maxCoordinate, maxCoordinate);
            if (glm::length(direction) < 1e-4f) {
                fail(std::format("{}: dir must not be zero", light.id));
            }
            light.direction = glm::normalize(direction);
            light.coneDegrees = readFloat(item, "coneDegrees", 1.0, 179.0);
        } else if (type != "point") {
            fail(std::format("{}: unknown light type \"{}\"", light.id, type));
        }
        light.position = readPosition(item);
        light.color = readVec3(item, "color", 0.0, 1.0);
        light.intensity = readFloat(item, "intensity", 0.0, 100.0);
        light.range = readFloat(item, "range", 0.1, 1000.0);
        if (item.has("castsShadow")) {
            light.castsShadow = item.boolean("castsShadow");
        }
        if (item.has("fixture")) {
            light.fixture = item.boolean("fixture");
        }
        if (item.has("flicker")) {
            light.flicker = readFloat(item, "flicker", 0.0, 1.0);
        }
        if (item.has("switch")) {
            switchReferences_.push_back(item.string("switch"));
        }
        item.finish();
        return light;
    }

    // Lights must be read first, so that "controls" can be resolved.
    void readSwitch(core::JsonObject& item, Level& level) {
        Switch wallSwitch;
        wallSwitch.id = readId(item);
        wallSwitch.position = readPosition(item);
        for (const std::string& name : item.strings("controls")) {
            std::size_t index = 0;
            while (index < level.lights.size() && level.lights[index].id != name) {
                ++index;
            }
            if (index == level.lights.size()) {
                fail(std::format("{}: controls unknown light \"{}\"", wallSwitch.id, name));
            }
            wallSwitch.lights.push_back(index);
        }
        if (item.has("breaker")) {
            wallSwitch.breaker = item.boolean("breaker");
        }
        item.finish();
        level.switches.push_back(std::move(wallSwitch));
    }

    // Every "switch" named by a light must exist.
    void checkSwitchReferences(const Level& level) const {
        for (const std::string& name : switchReferences_) {
            bool found = false;
            for (const Switch& wallSwitch : level.switches) {
                found = found || wallSwitch.id == name;
            }
            if (!found) {
                fail(std::format("a light names unknown switch \"{}\"", name));
            }
        }
    }

    GuardSpawn readGuard(core::JsonObject& item) {
        GuardSpawn guard;
        guard.id = readId(item);
        guard.type = item.string("type");
        guard.position = readVec3(item, "spawn", -maxCoordinate, maxCoordinate);
        for (core::JsonObject& point : item.objects("route")) {
            Waypoint waypoint;
            waypoint.position = readPosition(point);
            if (point.has("waitSeconds")) {
                waypoint.waitSeconds = readFloat(point, "waitSeconds", 0.0, 3600.0);
            }
            if (point.has("lookDegrees")) {
                waypoint.lookDegrees = readFloat(point, "lookDegrees", -360.0, 360.0);
            }
            point.finish();
            guard.route.push_back(waypoint);
        }
        if (guard.route.empty()) {
            fail(std::format("{}: route needs at least one point", guard.id));
        }
        if (item.has("loop")) {
            const std::string loop = item.string("loop");
            if (loop == "pingpong") {
                guard.loop = RouteLoop::PingPong;
            } else if (loop == "once") {
                guard.loop = RouteLoop::Once;
            } else if (loop != "loop") {
                fail(std::format("{}: unknown loop \"{}\"", guard.id, loop));
            }
        }
        if (item.has("notOnEasy")) {
            guard.notOnEasy = item.boolean("notOnEasy");
        }
        item.ignore({"floor"});
        item.finish();
        return guard;
    }

    Checkpoint readCheckpoint(core::JsonObject& item) {
        Checkpoint checkpoint;
        checkpoint.id = readId(item);
        checkpoint.position = readPosition(item);
        if (item.has("notOnHard")) {
            checkpoint.notOnHard = item.boolean("notOnHard");
        }
        item.finish();
        return checkpoint;
    }

    EntryPoint readEntryPoint(core::JsonObject& item) {
        EntryPoint entry;
        entry.id = readId(item);
        entry.name = item.string("name");
        entry.position = readPosition(item);
        if (item.has("facingDegrees")) {
            entry.facingDegrees = readFloat(item, "facingDegrees", -360.0, 360.0);
        }
        if (item.has("risk")) {
            entry.risk = item.string("risk");
            if (entry.risk != "low" && entry.risk != "medium" && entry.risk != "high") {
                fail(std::format("{}: risk must be low, medium or high", entry.id));
            }
        }
        if (item.has("note")) {
            entry.note = item.string("note");
        }
        if (item.has("requires")) {
            entry.requires_ = item.strings("requires");
        }
        if (item.has("grants")) {
            entry.grants = item.strings("grants");
        }
        item.finish();
        return entry;
    }

    Floor readFloor(core::JsonObject& item) {
        Floor floor;
        floor.id = readId(item);
        floor.label = item.string("label");
        floor.y = readFloat(item, "y", -maxCoordinate, maxCoordinate);
        item.finish();
        return floor;
    }

    Item readItem(core::JsonObject& item) {
        Item thing;
        thing.id = readId(item);
        const std::string type = item.string("type");
        if (type == "target") {
            thing.type = ItemType::Target;
        } else if (type == "keycard") {
            thing.type = ItemType::Keycard;
            thing.keycard = item.string("keycard");
        } else if (type != "loot") {
            fail(std::format("{}: unknown item type \"{}\"", thing.id, type));
        }
        thing.name = item.string("name");
        thing.position = readPosition(item);
        if (item.has("value")) {
            thing.value = item.integer("value", 0, 1000000);
        }
        item.finish();
        return thing;
    }

    Zone readZone(core::JsonObject& item) {
        Zone zone;
        zone.id = readId(item);
        zone.min = readVec3(item, "min", -maxCoordinate, maxCoordinate);
        zone.max = readVec3(item, "max", -maxCoordinate, maxCoordinate);
        if (zone.min.x >= zone.max.x || zone.min.y >= zone.max.y || zone.min.z >= zone.max.z) {
            fail(std::format("{}: min must be below max on every axis", zone.id));
        }
        item.finish();
        return zone;
    }

    // Zones and items must be read first.
    Objective readObjective(core::JsonObject& item, const Level& level, bool optional) {
        Objective objective;
        objective.id = readId(item);
        const std::string type = item.string("type");
        objective.text = item.string("text");
        if (type == "reachArea" || type == "escape") {
            objective.type =
                type == "escape" ? ObjectiveType::Escape : ObjectiveType::ReachArea;
            for (const std::string& name : item.strings("areas")) {
                objective.zones.push_back(indexOf(level.zones, name, objective.id, "zone"));
            }
            if (objective.zones.empty()) {
                fail(std::format("{}: areas needs at least one zone", objective.id));
            }
        } else if (type == "collect") {
            objective.item = indexOf(level.items, item.string("item"), objective.id, "item");
        } else if (type == "neverDetected") {
            objective.type = ObjectiveType::NeverDetected;
        } else if (type == "noHarm") {
            objective.type = ObjectiveType::NoHarm;
        } else if (type == "collectOnly") {
            objective.type = ObjectiveType::CollectOnly;
        } else {
            fail(std::format("{}: unknown objective type \"{}\"", objective.id, type));
        }
        const bool rule = objective.type == ObjectiveType::NeverDetected ||
                          objective.type == ObjectiveType::NoHarm ||
                          objective.type == ObjectiveType::CollectOnly;
        if (rule != optional) {
            fail(std::format("{}: a {} objective cannot be {}", objective.id, type,
                             optional ? "optional" : "primary"));
        }
        if (item.has("bonus")) {
            objective.bonus = item.integer("bonus", 0, 1000000);
        }
        item.finish();
        return objective;
    }

    Lift readLift(core::JsonObject& item) {
        Lift lift;
        lift.id = readId(item);
        lift.panel = readVec3(item, "panel", -maxCoordinate, maxCoordinate);
        lift.to = readVec3(item, "to", -maxCoordinate, maxCoordinate);
        if (item.has("facingDegrees")) {
            lift.facingDegrees = readFloat(item, "facingDegrees", -360.0, 360.0);
        }
        lift.label = item.string("label");
        item.finish();
        return lift;
    }

    CameraSpawn readCamera(core::JsonObject& item) {
        CameraSpawn camera;
        camera.id = readId(item);
        camera.position = readPosition(item);
        camera.facingDegrees = readFloat(item, "facingDegrees", -360.0, 360.0);
        item.ignore({"floor"});
        item.finish();
        return camera;
    }

    Laser readLaser(core::JsonObject& item) {
        Laser laser;
        laser.id = readId(item);
        laser.from = readVec3(item, "from", -maxCoordinate, maxCoordinate);
        laser.to = readVec3(item, "to", -maxCoordinate, maxCoordinate);
        laser.heights = item.numbers("heights", 0.05, 10.0);
        if (laser.heights.empty()) {
            fail(std::format("{}: heights needs at least one beam", laser.id));
        }
        if (item.has("onSeconds") || item.has("offSeconds")) {
            laser.onSeconds = readFloat(item, "onSeconds", 0.1, 600.0);
            laser.offSeconds = readFloat(item, "offSeconds", 0.1, 600.0);
        }
        if (item.has("phaseSeconds")) {
            laser.phaseSeconds = readFloat(item, "phaseSeconds", 0.0, 600.0);
        }
        item.ignore({"floor"});
        item.finish();
        return laser;
    }

    Sensor readSensor(core::JsonObject& item) {
        Sensor sensor;
        sensor.id = readId(item);
        sensor.position = readPosition(item);
        sensor.min = readVec3(item, "min", -maxCoordinate, maxCoordinate);
        sensor.max = readVec3(item, "max", -maxCoordinate, maxCoordinate);
        if (sensor.min.x >= sensor.max.x || sensor.min.y >= sensor.max.y ||
            sensor.min.z >= sensor.max.z) {
            fail(std::format("{}: min must be below max on every axis", sensor.id));
        }
        item.ignore({"floor"});
        item.finish();
        return sensor;
    }

    Anchor readAnchor(core::JsonObject& item) {
        Anchor anchor;
        anchor.id = readId(item);
        anchor.position = readPosition(item);
        anchor.land = readVec3(item, "land", -maxCoordinate, maxCoordinate);
        item.ignore({"floor"});
        item.finish();
        return anchor;
    }

    [[noreturn]] void fail(const std::string& problem) const {
        throw core::ConfigError(std::format("{}: {}", file_, problem));
    }

private:
    template <typename T>
    std::size_t indexOf(const std::vector<T>& list, const std::string& name,
                        const std::string& asking, const char* what) const {
        for (std::size_t i = 0; i < list.size(); ++i) {
            if (list[i].id == name) {
                return i;
            }
        }
        fail(std::format("{}: unknown {} \"{}\"", asking, what, name));
    }

    Material readMaterial(const std::string& id, const std::string& name) const {
        if (name == "concrete") return Material::Concrete;
        if (name == "carpet") return Material::Carpet;
        if (name == "metal") return Material::Metal;
        if (name == "glass") return Material::Glass;
        if (name == "grass") return Material::Grass;
        if (name == "gravel") return Material::Gravel;
        if (name == "polished") return Material::Polished;
        fail(std::format("{}: unknown material \"{}\"", id, name));
    }

    const std::string& file_;
    std::vector<std::string>& warnings_;
    std::set<std::string> ids_;
    std::vector<std::string> switchReferences_;
};

} // namespace

ColorGrade readColorGrade(core::JsonObject& object) {
    // Narrow ranges: a strong grade would make the dark look other than it plays.
    ColorGrade grade;
    grade.saturation = readFloat(object, "saturation", 0.5, 1.5);
    grade.contrast = readFloat(object, "contrast", 0.8, 1.2);
    grade.shadowTint = readVec3(object, "shadowTint", 0.8, 1.2);
    grade.highlightTint = readVec3(object, "highlightTint", 0.8, 1.2);
    object.finish();
    return grade;
}

Level parseLevel(const nlohmann::json& json, const std::string& fileName,
                 std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    Loader loader(fileName, warnings);
    if (const int version = root.integer("version", 0, 1000000); version != 1) {
        loader.fail(std::format("version: expected 1, found {}", version));
    }

    Level level;
    const std::string text = json.dump();
    level.checksum = core::crc32(
        {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()});
    level.id = root.string("id");
    level.name = root.string("name");
    level.ambientLight = readFloat(root, "ambientLight", 0.0, 1.0);
    if (root.has("grade")) {
        core::JsonObject grade = root.object("grade");
        level.grade = readColorGrade(grade);
    }
    for (core::JsonObject& item : root.objects("geometry")) {
        loader.readGeometry(item, level);
    }
    if (root.has("doors")) {
        for (core::JsonObject& item : root.objects("doors")) {
            level.doors.push_back(loader.readDoor(item));
        }
    }
    if (root.has("props")) {
        for (core::JsonObject& item : root.objects("props")) {
            loader.readProp(item, level);
        }
    }
    if (root.has("cameras")) {
        for (core::JsonObject& item : root.objects("cameras")) {
            level.cameras.push_back(loader.readCamera(item));
        }
    }
    if (root.has("lasers")) {
        for (core::JsonObject& item : root.objects("lasers")) {
            level.lasers.push_back(loader.readLaser(item));
        }
    }
    if (root.has("sensors")) {
        for (core::JsonObject& item : root.objects("sensors")) {
            level.sensors.push_back(loader.readSensor(item));
        }
    }
    if (root.has("anchors")) {
        for (core::JsonObject& item : root.objects("anchors")) {
            level.anchors.push_back(loader.readAnchor(item));
        }
    }
    if (root.has("terminals")) {
        for (core::JsonObject& item : root.objects("terminals")) {
            loader.readTerminal(item, level);
        }
    }
    for (core::JsonObject& item : root.objects("lights")) {
        level.lights.push_back(loader.readLight(item));
    }
    if (root.has("switches")) {
        for (core::JsonObject& item : root.objects("switches")) {
            loader.readSwitch(item, level);
        }
    }
    loader.checkSwitchReferences(level);
    if (root.has("seed")) {
        level.seed = static_cast<std::uint64_t>(root.integer("seed", 0, 1000000000));
    }
    if (root.has("guards")) {
        for (core::JsonObject& item : root.objects("guards")) {
            level.guards.push_back(loader.readGuard(item));
        }
    }
    if (root.has("reinforcements")) {
        for (core::JsonObject& item : root.objects("reinforcements")) {
            level.reinforcements.push_back(loader.readGuard(item));
        }
    }
    if (root.has("checkpoints")) {
        for (core::JsonObject& item : root.objects("checkpoints")) {
            level.checkpoints.push_back(loader.readCheckpoint(item));
        }
    }
    if (root.has("hardGuards")) {
        for (core::JsonObject& item : root.objects("hardGuards")) {
            level.hardGuards.push_back(loader.readGuard(item));
        }
    }
    if (root.has("easyCheckpoints")) {
        for (core::JsonObject& item : root.objects("easyCheckpoints")) {
            level.easyCheckpoints.push_back(loader.readCheckpoint(item));
        }
    }
    for (core::JsonObject& item : root.objects("entryPoints")) {
        level.entryPoints.push_back(loader.readEntryPoint(item));
    }
    if (level.entryPoints.empty()) {
        loader.fail("entryPoints: at least one is needed to place the camera");
    }

    if (root.has("description")) {
        level.description = root.string("description");
    }
    if (root.has("floors")) {
        for (core::JsonObject& item : root.objects("floors")) {
            level.floors.push_back(loader.readFloor(item));
        }
        std::sort(level.floors.begin(), level.floors.end(),
                  [](const Floor& a, const Floor& b) { return a.y < b.y; });
    }
    if (root.has("zones")) {
        for (core::JsonObject& item : root.objects("zones")) {
            level.zones.push_back(loader.readZone(item));
        }
    }
    if (root.has("items")) {
        for (core::JsonObject& item : root.objects("items")) {
            level.items.push_back(loader.readItem(item));
        }
    }
    if (root.has("objectives")) {
        auto objectives = root.object("objectives");
        for (core::JsonObject& item : objectives.objects("primary")) {
            level.objectives.push_back(loader.readObjective(item, level, false));
        }
        if (objectives.has("optional")) {
            for (core::JsonObject& item : objectives.objects("optional")) {
                level.optionals.push_back(loader.readObjective(item, level, true));
            }
        }
        objectives.finish();
    }
    if (root.has("lifts")) {
        for (core::JsonObject& item : root.objects("lifts")) {
            level.lifts.push_back(loader.readLift(item));
        }
    }
    if (root.has("startClockMinutes")) {
        level.startMinutes = root.integer("startClockMinutes", 0, 1439);
    }
    if (root.has("targetSeconds")) {
        level.targetSeconds = readFloat(root, "targetSeconds", 1.0, 36000.0);
    }
    root.finish();
    return level;
}

std::optional<std::size_t> floorAt(const std::vector<Floor>& floors, float y) {
    // Half a storey's slack downwards, for a body on a step or in the air.
    constexpr float slack = 0.5f;
    std::optional<std::size_t> found;
    for (std::size_t i = 0; i < floors.size(); ++i) {
        if (i == 0 || floors[i].y <= y + slack) {
            found = i;
        }
    }
    return found;
}

} // namespace ns::world
