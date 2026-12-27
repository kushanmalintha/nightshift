#pragma once

#include <nlohmann/json.hpp>

#include <array>
#include <filesystem>
#include <initializer_list>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace ns::core {

// Bad or missing game data. The message names the file and the field.
class ConfigError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Throws ConfigError if the file cannot be read or is not valid JSON.
nlohmann::json loadJsonFile(const std::filesystem::path& path);

// Reads one JSON object with the validation rules of docs/DATA_FORMATS.md section 10:
// missing fields throw, out-of-range numbers are clamped with a warning, and
// finish() warns about fields nothing read.
class JsonObject {
public:
    // The json value and the warnings list must outlive this object.
    JsonObject(const nlohmann::json& value, std::string file, std::string path,
               std::vector<std::string>& warnings);

    bool has(std::string_view key) const { return value_.contains(key); }
    std::vector<std::string> keys() const; // of this object, in name order
    // Accepts fields that are part of the format but not read yet, so finish() stays quiet.
    void ignore(std::initializer_list<std::string_view> keys);

    JsonObject object(std::string_view key);
    std::vector<JsonObject> objects(std::string_view key); // an array of objects
    double number(std::string_view key, double min, double max);
    int integer(std::string_view key, int min, int max);
    bool boolean(std::string_view key);
    std::string string(std::string_view key);
    std::vector<std::string> strings(std::string_view key); // an array of strings
    std::vector<float> numbers(std::string_view key, double min, double max); // an array
    std::array<float, 3> vec3(std::string_view key, double min, double max);

    void finish();

private:
    const nlohmann::json& require(std::string_view key);
    std::string fieldName(std::string_view key) const;
    [[noreturn]] void fail(std::string_view field, std::string_view problem) const;
    double clampWithWarning(const std::string& field, double value, double min, double max);

    const nlohmann::json& value_;
    std::string file_;
    std::string path_;
    std::vector<std::string>& warnings_;
    std::set<std::string, std::less<>> used_;
};

} // namespace ns::core
