#include "world/level.h"

#include "core/json_reader.h"

#include <glm/geometric.hpp>

#include <format>
#include <set>

namespace ns::world {
namespace {

constexpr double maxCoordinate = 10000.0;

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
        item.ignore({"lockTier", "keycard"});
        item.finish();
        return door;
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
        item.ignore({"castsShadow", "switch", "flicker"});
        item.finish();
        return light;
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
    for (core::JsonObject& item : root.objects("lights")) {
        level.lights.push_back(loader.readLight(item));
    }
    for (core::JsonObject& item : root.objects("entryPoints")) {
        level.entryPoints.push_back(loader.readEntryPoint(item));
    }
    if (level.entryPoints.empty()) {
        loader.fail("entryPoints: at least one is needed to place the camera");
    }

    // Parts of the format that later milestones read.
    root.ignore({"description", "seed", "floors", "switches", "props", "terminals",
                 "guards", "cameras", "objectives", "checkpoints", "zones"});
    root.finish();
    return level;
}

} // namespace ns::world
