#include "world/level.h"

#include "core/json_reader.h"

#include <glm/geometric.hpp>

#include <cmath>
#include <format>
#include <set>
#include <utility>

namespace ns::world {
namespace {

constexpr double maxCoordinate = 10000.0;
const glm::vec3 lockerSize{0.9f, 2.0f, 0.6f}; // width, height, depth, facing along Z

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
            warnings_.push_back(std::format("{}: {}: {} are not supported yet, skipped", file_, id,
                                            type));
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

    Door readDoor(core::JsonObject& item) {
        Door door;
        door.id = readId(item);
        door.center = readPosition(item);
        door.size = readVec3(item, "size", 0.01, maxCoordinate);
        door.locked = item.boolean("locked");
        if (item.has("lockTier")) {
            door.lockTier = item.integer("lockTier", 1, 3);
        }
        item.ignore({"keycard"});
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

    // Doors must be read first, so that "target" can be resolved.
    void readTerminal(core::JsonObject& item, Level& level) {
        Terminal terminal;
        terminal.id = readId(item);
        terminal.position = readPosition(item);
        if (const std::string action = item.string("action"); action != "openDoor") {
            fail(std::format("{}: unknown action \"{}\"", terminal.id, action));
        }
        const std::string target = item.string("target");
        while (terminal.door < level.doors.size() && level.doors[terminal.door].id != target) {
            ++terminal.door;
        }
        if (terminal.door == level.doors.size()) {
            fail(std::format("{}: target is unknown door \"{}\"", terminal.id, target));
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
        item.ignore({"floor"});
        item.finish();
        return guard;
    }

    Checkpoint readCheckpoint(core::JsonObject& item) {
        Checkpoint checkpoint;
        checkpoint.id = readId(item);
        checkpoint.position = readPosition(item);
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
        item.ignore({"risk", "requires"});
        item.finish();
        return entry;
    }

    [[noreturn]] void fail(const std::string& problem) const {
        throw core::ConfigError(std::format("{}: {}", file_, problem));
    }

private:
    Material readMaterial(const std::string& id, const std::string& name) const {
        if (name == "concrete") return Material::Concrete;
        if (name == "carpet") return Material::Carpet;
        if (name == "metal") return Material::Metal;
        if (name == "glass") return Material::Glass;
        fail(std::format("{}: unknown material \"{}\"", id, name));
    }

    const std::string& file_;
    std::vector<std::string>& warnings_;
    std::set<std::string> ids_;
    std::vector<std::string> switchReferences_;
};

} // namespace

Level parseLevel(const nlohmann::json& json, const std::string& fileName,
                 std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    Loader loader(fileName, warnings);
    if (const int version = root.integer("version", 0, 1000000); version != 1) {
        loader.fail(std::format("version: expected 1, found {}", version));
    }

    Level level;
    level.id = root.string("id");
    level.name = root.string("name");
    level.ambientLight = readFloat(root, "ambientLight", 0.0, 1.0);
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
    for (core::JsonObject& item : root.objects("entryPoints")) {
        level.entryPoints.push_back(loader.readEntryPoint(item));
    }
    if (level.entryPoints.empty()) {
        loader.fail("entryPoints: at least one is needed to place the camera");
    }

    // Parts of the format that later milestones read.
    root.ignore({"description", "floors", "cameras", "objectives", "zones"});
    root.finish();
    return level;
}

} // namespace ns::world
