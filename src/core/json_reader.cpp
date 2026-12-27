#include "core/json_reader.h"

#include <algorithm>
#include <format>
#include <fstream>
#include <utility>

namespace ns::core {

nlohmann::json loadJsonFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw ConfigError(std::format("{}: cannot open file", path.generic_string()));
    }
    try {
        return nlohmann::json::parse(in);
    } catch (const nlohmann::json::parse_error& e) {
        throw ConfigError(std::format("{}: {}", path.generic_string(), e.what()));
    }
}

JsonObject::JsonObject(const nlohmann::json& value, std::string file, std::string path,
                       std::vector<std::string>& warnings)
    : value_(value), file_(std::move(file)), path_(std::move(path)), warnings_(warnings) {
    if (!value_.is_object()) {
        fail(path_.empty() ? "(root)" : path_, "expected an object");
    }
}

std::vector<std::string> JsonObject::keys() const {
    std::vector<std::string> names;
    for (const auto& item : value_.items()) {
        names.push_back(item.key());
    }
    return names;
}

void JsonObject::ignore(std::initializer_list<std::string_view> keys) {
    for (const std::string_view key : keys) {
        used_.emplace(key);
    }
}

std::vector<JsonObject> JsonObject::objects(std::string_view key) {
    const auto& value = require(key);
    if (!value.is_array()) {
        fail(fieldName(key), "expected an array");
    }
    std::vector<JsonObject> result;
    result.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        result.emplace_back(value[i], file_, std::format("{}[{}]", fieldName(key), i), warnings_);
    }
    return result;
}

JsonObject JsonObject::object(std::string_view key) {
    return {require(key), file_, fieldName(key), warnings_};
}

double JsonObject::number(std::string_view key, double min, double max) {
    const auto& value = require(key);
    if (!value.is_number()) {
        fail(fieldName(key), "expected a number");
    }
    return clampWithWarning(fieldName(key), value.get<double>(), min, max);
}

int JsonObject::integer(std::string_view key, int min, int max) {
    const auto& value = require(key);
    if (!value.is_number_integer()) {
        fail(fieldName(key), "expected a whole number");
    }
    return static_cast<int>(clampWithWarning(fieldName(key), value.get<double>(), min, max));
}

bool JsonObject::boolean(std::string_view key) {
    const auto& value = require(key);
    if (!value.is_boolean()) {
        fail(fieldName(key), "expected true or false");
    }
    return value.get<bool>();
}

std::string JsonObject::string(std::string_view key) {
    const auto& value = require(key);
    if (!value.is_string()) {
        fail(fieldName(key), "expected a string");
    }
    return value.get<std::string>();
}

std::vector<std::string> JsonObject::strings(std::string_view key) {
    const auto& value = require(key);
    if (!value.is_array() ||
        !std::all_of(value.begin(), value.end(), [](const auto& v) { return v.is_string(); })) {
        fail(fieldName(key), "expected an array of strings");
    }
    return value.get<std::vector<std::string>>();
}

std::vector<float> JsonObject::numbers(std::string_view key, double min, double max) {
    const auto& value = require(key);
    if (!value.is_array() ||
        !std::all_of(value.begin(), value.end(), [](const auto& v) { return v.is_number(); })) {
        fail(fieldName(key), "expected an array of numbers");
    }
    std::vector<float> result;
    result.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        const std::string field = std::format("{}[{}]", fieldName(key), i);
        result.push_back(
            static_cast<float>(clampWithWarning(field, value[i].get<double>(), min, max)));
    }
    return result;
}

std::array<float, 3> JsonObject::vec3(std::string_view key, double min, double max) {
    const auto& value = require(key);
    if (!value.is_array() || value.size() != 3 ||
        !std::all_of(value.begin(), value.end(), [](const auto& v) { return v.is_number(); })) {
        fail(fieldName(key), "expected an array of 3 numbers");
    }
    std::array<float, 3> result{};
    for (std::size_t i = 0; i < result.size(); ++i) {
        const std::string field = std::format("{}[{}]", fieldName(key), i);
        result[i] = static_cast<float>(clampWithWarning(field, value[i].get<double>(), min, max));
    }
    return result;
}

void JsonObject::finish() {
    for (const auto& item : value_.items()) {
        if (!used_.contains(item.key())) {
            warnings_.push_back(
                std::format("{}: {}: unknown field ignored", file_, fieldName(item.key())));
        }
    }
}

const nlohmann::json& JsonObject::require(std::string_view key) {
    const auto it = value_.find(key);
    if (it == value_.end()) {
        fail(fieldName(key), "missing required field");
    }
    used_.emplace(key);
    return *it;
}

std::string JsonObject::fieldName(std::string_view key) const {
    return path_.empty() ? std::string(key) : std::format("{}.{}", path_, key);
}

void JsonObject::fail(std::string_view field, std::string_view problem) const {
    throw ConfigError(std::format("{}: {}: {}", file_, field, problem));
}

double JsonObject::clampWithWarning(const std::string& field, double value, double min, double max) {
    const double clamped = std::clamp(value, min, max);
    if (clamped != value) {
        warnings_.push_back(std::format("{}: {}: {} is out of range, using {}", file_, field, value,
                                        clamped));
    }
    return clamped;
}

} // namespace ns::core
